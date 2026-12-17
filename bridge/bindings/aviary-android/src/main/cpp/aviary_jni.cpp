#include <jni.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <type_traits>
#include <utility>

#include "aviary_c.h"

namespace {

JavaVM* g_vm = nullptr;

struct CallbackMethods {
  jclass owner;
  jmethodID event;
  jmethodID finalized;
  jmethodID transactions;
  jmethodID justify;
  jmethodID verify;
  jmethodID proposer;
};
CallbackMethods g_callbacks{};

void wipe(void* data, std::size_t size) {
  std::memset(data, 0, size);
  __asm__ volatile("" : : "r"(data) : "memory");
}

void throw_out_of_memory(JNIEnv* env) {
  if (jclass type = env->FindClass("java/lang/OutOfMemoryError")) env->ThrowNew(type, "native copy");
}

jbyteArray to_java(JNIEnv* env, const void* data, std::size_t size) {
  if (size > INT32_MAX) {
    throw_out_of_memory(env);
    return nullptr;
  }
  jbyteArray array = env->NewByteArray(static_cast<jsize>(size));
  if (array != nullptr && size != 0)
    env->SetByteArrayRegion(array, 0, static_cast<jsize>(size), static_cast<const jbyte*>(data));
  return array;
}

/// The arguments of one call. An array argument is copied next to the others in
/// one block, which is wiped before it is released. Its word holds the size of
/// an element, negative when the engine writes to it.
class Arguments {
 public:
  static constexpr jsize kMax = 24;

  Arguments(JNIEnv* env, jlongArray words, jobjectArray arrays)
      : env_(env), arrays_(arrays), count_(env->GetArrayLength(words)) {
    std::fill(std::begin(offsets_), std::end(offsets_), -1);
    env->GetLongArrayRegion(words, 0, count_, words_);
    for (jsize i = 0; i < count_; ++i) {
      jobject array = env->GetObjectArrayElement(arrays, i);
      if (array == nullptr) continue;
      lengths_[i] = env->GetArrayLength(static_cast<jarray>(array));
      offsets_[i] = static_cast<std::ptrdiff_t>(size_);
      size_ += (static_cast<std::size_t>(lengths_[i]) * width(i) + 15) & ~std::size_t{7};
      env->DeleteLocalRef(array);
    }
    block_ = size_ <= sizeof(small_) ? small_ : static_cast<unsigned char*>(std::malloc(size_));
    if (block_ == nullptr) {
      throw_out_of_memory(env);
      return;
    }
    transfer([](JNIEnv* e, jarray a, jsize n, int w, unsigned char* p) {
      switch (w) {
        case 1: e->GetByteArrayRegion(static_cast<jbyteArray>(a), 0, n, reinterpret_cast<jbyte*>(p)); break;
        case 2: e->GetShortArrayRegion(static_cast<jshortArray>(a), 0, n, reinterpret_cast<jshort*>(p)); break;
        case 4: e->GetIntArrayRegion(static_cast<jintArray>(a), 0, n, reinterpret_cast<jint*>(p)); break;
        default: e->GetLongArrayRegion(static_cast<jlongArray>(a), 0, n, reinterpret_cast<jlong*>(p)); break;
      }
    }, false);
  }

  ~Arguments() {
    if (block_ == nullptr) return;
    wipe(block_, size_);
    if (block_ != small_) std::free(block_);
  }

  Arguments(const Arguments&) = delete;
  Arguments& operator=(const Arguments&) = delete;

  bool ready() const { return block_ != nullptr; }

  template <typename T>
  T get(std::size_t index) const {
    if constexpr (std::is_pointer_v<T>) {
      const void* address = offsets_[index] >= 0 ? static_cast<const void*>(block_ + offsets_[index])
                                                 : reinterpret_cast<const void*>(static_cast<std::uintptr_t>(words_[index]));
      return reinterpret_cast<T>(const_cast<void*>(address));
    } else {
      static_assert(std::is_integral_v<T> || std::is_enum_v<T>);
      return static_cast<T>(words_[index]);
    }
  }

  void copy_back() {
    transfer([](JNIEnv* e, jarray a, jsize n, int w, unsigned char* p) {
      switch (w) {
        case 1: e->SetByteArrayRegion(static_cast<jbyteArray>(a), 0, n, reinterpret_cast<jbyte*>(p)); break;
        case 2: e->SetShortArrayRegion(static_cast<jshortArray>(a), 0, n, reinterpret_cast<jshort*>(p)); break;
        case 4: e->SetIntArrayRegion(static_cast<jintArray>(a), 0, n, reinterpret_cast<jint*>(p)); break;
        default: e->SetLongArrayRegion(static_cast<jlongArray>(a), 0, n, reinterpret_cast<jlong*>(p)); break;
      }
    }, true);
  }

 private:
  int width(jsize i) const { return static_cast<int>(words_[i] < 0 ? -words_[i] : words_[i]); }

  template <typename Copy>
  void transfer(Copy copy, bool written_only) {
    for (jsize i = 0; i < count_; ++i) {
      if (offsets_[i] < 0 || (written_only && words_[i] > 0)) continue;
      auto array = static_cast<jarray>(env_->GetObjectArrayElement(arrays_, i));
      copy(env_, array, lengths_[i], width(i), block_ + offsets_[i]);
      env_->DeleteLocalRef(array);
    }
  }

  JNIEnv* env_;
  jobjectArray arrays_;
  jsize count_;
  jlong words_[kMax] = {};
  jsize lengths_[kMax] = {};
  std::ptrdiff_t offsets_[kMax];
  std::size_t size_ = 0;
  unsigned char* block_ = nullptr;
  alignas(8) unsigned char small_[512];
};

/// Puts a result's bytes in answer[0], or the engine's message in answer[1].
void take(JNIEnv* env, AviaryBufferResult result, jobjectArray answer) {
  const bool failed = result.error != nullptr && (result.buf.data == nullptr || result.buf.len == 0);
  jbyteArray bytes = failed ? to_java(env, result.error, std::strlen(result.error))
                            : to_java(env, result.buf.data, result.buf.len);
  if (failed) aviary_str_free(result.error);
  else aviary_buffer_free(&result.buf);
  if (bytes != nullptr) env->SetObjectArrayElement(answer, failed ? 1 : 0, bytes);
}

using Function = void (*)();

template <typename R, typename... A, std::size_t... I>
jlong invoke(JNIEnv* env, Function function, const Arguments& arguments, jobjectArray answer, std::index_sequence<I...>) {
  auto call = [&] { return reinterpret_cast<R (*)(A...)>(function)(arguments.get<A>(I)...); };
  if constexpr (std::is_void_v<R>) {
    call();
    return 0;
  } else if constexpr (std::is_same_v<R, AviaryBufferResult>) {
    take(env, call(), answer);
    return 0;
  } else if constexpr (std::is_same_v<R, const char*>) {
    const char* text = call();
    if (jbyteArray bytes = to_java(env, text, std::strlen(text))) env->SetObjectArrayElement(answer, 0, bytes);
    return 0;
  } else if constexpr (std::is_pointer_v<R>) {
    return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(call()));
  } else {
    return static_cast<jlong>(call());
  }
}

using Invoker = jlong (*)(JNIEnv*, Function, const Arguments&, jobjectArray);

template <typename R, typename... A>
jlong invoke_as(JNIEnv* env, Function function, const Arguments& arguments, jobjectArray answer) {
  return invoke<R, A...>(env, function, arguments, answer, std::index_sequence_for<A...>{});
}

struct Entry {
  const char* name;
  Function function;
  Invoker invoker;
  jsize parameters;
};

template <typename R, typename... A>
Entry entry(const char* name, R (*function)(A...)) {
  static_assert(sizeof...(A) <= Arguments::kMax);
  return {name, reinterpret_cast<Function>(function), &invoke_as<R, A...>, static_cast<jsize>(sizeof...(A))};
}

#define AVIARY_FUNCTION(name) entry(#name, &name),
const Entry kFunctions[] = {
#include "functions.inc"
};
#undef AVIARY_FUNCTION

/// The environment of the current thread, attached for the length of a callback
/// when the engine calls from a thread of its own.
class Scope {
 public:
  Scope() {
    if (g_vm->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) == JNI_EDETACHED)
      attached_ = g_vm->AttachCurrentThread(&env_, nullptr) == JNI_OK;
    if (env_ != nullptr && env_->PushLocalFrame(8) != JNI_OK) {
      env_->ExceptionClear();
      env_ = nullptr;
    }
  }
  ~Scope() {
    if (env_ != nullptr) {
      if (env_->ExceptionCheck()) env_->ExceptionClear();
      env_->PopLocalFrame(nullptr);
    }
    if (attached_) g_vm->DetachCurrentThread();
  }
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;

  JNIEnv* env() const { return env_; }

 private:
  JNIEnv* env_ = nullptr;
  bool attached_ = false;
};

jlong key(void* context) { return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(context)); }

int answer_with(JNIEnv* env, jobject value, std::uint8_t* out, std::size_t capacity, std::size_t* out_length) {
  if (env->ExceptionCheck() || value == nullptr) return 0;
  auto bytes = static_cast<jbyteArray>(value);
  const jsize length = env->GetArrayLength(bytes);
  if (static_cast<std::size_t>(length) > capacity) return 0;
  env->GetByteArrayRegion(bytes, 0, length, reinterpret_cast<jbyte*>(out));
  *out_length = static_cast<std::size_t>(length);
  return 1;
}

void on_event(void* context, const char* json, std::size_t length) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return;
  if (jbyteArray bytes = to_java(env, json, length))
    env->CallStaticVoidMethod(g_callbacks.owner, g_callbacks.event, key(context), bytes);
}

void on_finalized(void* context, std::uint64_t chain, const std::uint8_t* block, std::size_t length) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return;
  if (jbyteArray bytes = to_java(env, block, length))
    env->CallStaticVoidMethod(g_callbacks.owner, g_callbacks.finalized, key(context), static_cast<jlong>(chain), bytes);
}

int on_transactions(void* context, std::uint64_t chain, std::uint64_t timestamp, std::uint8_t* out,
                    std::size_t capacity, std::size_t* out_length) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return 0;
  jobject value = env->CallStaticObjectMethod(g_callbacks.owner, g_callbacks.transactions, key(context),
                                              static_cast<jlong>(chain), static_cast<jlong>(timestamp));
  return answer_with(env, value, out, capacity, out_length);
}

int on_justify(void* context, const std::uint8_t* block, std::size_t length, std::uint8_t* out,
               std::size_t capacity, std::size_t* out_length) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return 0;
  jbyteArray bytes = to_java(env, block, length);
  if (bytes == nullptr) return 0;
  jobject value = env->CallStaticObjectMethod(g_callbacks.owner, g_callbacks.justify, key(context), bytes);
  return answer_with(env, value, out, capacity, out_length);
}

int on_verify(void* context, const std::uint8_t* block, std::size_t length, const std::uint8_t* justification,
              std::size_t justification_length) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return 0;
  jbyteArray bytes = to_java(env, block, length);
  jbyteArray proof = bytes == nullptr ? nullptr : to_java(env, justification, justification_length);
  if (proof == nullptr) return 0;
  const jboolean valid =
      env->CallStaticBooleanMethod(g_callbacks.owner, g_callbacks.verify, key(context), bytes, proof);
  return !env->ExceptionCheck() && valid == JNI_TRUE ? 1 : 0;
}

std::uint32_t on_proposer(void* context, std::uint64_t height, std::uint32_t validators) {
  Scope scope;
  JNIEnv* env = scope.env();
  if (env == nullptr) return 0;
  const jint index = env->CallStaticIntMethod(g_callbacks.owner, g_callbacks.proposer, key(context),
                                              static_cast<jlong>(height), static_cast<jint>(validators));
  return env->ExceptionCheck() ? 0 : static_cast<std::uint32_t>(index);
}

template <typename F>
jlong address_of(F* function) {
  return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(function));
}

jint find(JNIEnv* env, jclass, jstring name) {
  const char* wanted = env->GetStringUTFChars(name, nullptr);
  if (wanted == nullptr) return -1;
  const Entry* found = std::lower_bound(std::begin(kFunctions), std::end(kFunctions), wanted,
                                        [](const Entry& e, const char* n) { return std::strcmp(e.name, n) < 0; });
  const bool exact = found != std::end(kFunctions) && std::strcmp(found->name, wanted) == 0;
  env->ReleaseStringUTFChars(name, wanted);
  return exact ? static_cast<jint>(found - std::begin(kFunctions)) : -1;
}

jint parameters(JNIEnv*, jclass, jint index) { return kFunctions[index].parameters; }

jlong call(JNIEnv* env, jclass, jint index, jlongArray words, jobjectArray arrays, jobjectArray answer) {
  const Entry& entry = kFunctions[index];
  Arguments arguments(env, words, arrays);
  if (!arguments.ready()) return 0;
  const jlong result = entry.invoker(env, entry.function, arguments, answer);
  if (!env->ExceptionCheck()) arguments.copy_back();
  return result;
}

jlong callback(JNIEnv*, jclass, jint kind) {
  switch (kind) {
    case 0: return address_of(&on_event);
    case 1: return address_of(&on_finalized);
    case 2: return address_of(&on_transactions);
    case 3: return address_of(&on_justify);
    case 4: return address_of(&on_verify);
    default: return address_of(&on_proposer);
  }
}

bool register_natives(JNIEnv* env) {
  const JNINativeMethod methods[] = {
      {"find", "(Ljava/lang/String;)I", reinterpret_cast<void*>(&find)},
      {"parameters", "(I)I", reinterpret_cast<void*>(&parameters)},
      {"call", "(I[J[Ljava/lang/Object;[[B)J", reinterpret_cast<void*>(&call)},
      {"callback", "(I)J", reinterpret_cast<void*>(&callback)},
  };
  jclass owner = env->FindClass("aviary/NativeMethods");
  return owner != nullptr && env->RegisterNatives(owner, methods, std::size(methods)) == JNI_OK;
}

bool find_callbacks(JNIEnv* env) {
  jclass local = env->FindClass("aviary/Callbacks");
  if (local == nullptr) return false;
  auto owner = static_cast<jclass>(env->NewGlobalRef(local));
  auto method = [&](const char* name, const char* type) {
    return env->ExceptionCheck() ? nullptr : env->GetStaticMethodID(owner, name, type);
  };
  g_callbacks = {owner,
                 method("event", "(J[B)V"),
                 method("finalized", "(JJ[B)V"),
                 method("transactions", "(JJJ)[B"),
                 method("justify", "(J[B)[B"),
                 method("verify", "(J[B[B)Z"),
                 method("proposer", "(JJI)I")};
  return !env->ExceptionCheck();
}

}  // namespace

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void*) {
  g_vm = vm;
  JNIEnv* env = nullptr;
  if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
  return register_natives(env) && find_callbacks(env) ? JNI_VERSION_1_6 : JNI_ERR;
}

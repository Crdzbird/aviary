part of '../aviary_native.dart';

extension _AviaryFailure on Aviary {
  /// The reason the engine gives for the call that just failed on this
  /// isolate, as an exception about [what].
  AviaryException _failure(String what) {
    final code = lib
        .fn<_IntVoid>('aviary_last_status')
        .asFunction<int Function()>()();
    final reason = _cString('aviary_last_error');
    final message = reason.isEmpty ? '$what failed' : '$what failed: $reason';
    if (code == AviaryStatus.ok.code) return AviaryException(message);
    return AviaryException(message, AviaryStatus.fromCode(code));
  }

  /// Returns [h], or throws the engine's reason when it is null.
  Pointer<Void> _requireHandle(Pointer<Void> h, String what) {
    if (h == nullptr) throw _failure(what);
    return h;
  }
}

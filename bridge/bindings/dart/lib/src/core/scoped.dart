part of '../aviary_native.dart';

/// Copies [inputs] into one native block for [body], then wipes and frees
/// it: one allocation per call, and secret inputs such as keys do not linger
/// in freed memory. An empty input still gets a valid, zeroed byte.
R _scoped<R>(List<Uint8List> inputs, R Function(List<Pointer<Uint8>>) body) {
  var size = 1;
  for (final d in inputs) {
    size += d.isEmpty ? 1 : d.length;
  }
  final words = (size + 7) >> 3;
  final block = malloc<Uint64>(words);
  final bytes = block.cast<Uint8>();
  final view = bytes.asTypedList(size);
  final ptrs = <Pointer<Uint8>>[];
  var at = 0;
  for (final d in inputs) {
    ptrs.add(bytes + at);
    view.setAll(at, d);
    if (d.isEmpty) view[at] = 0;
    at += d.isEmpty ? 1 : d.length;
  }
  try {
    return body(ptrs);
  } finally {
    _wipe(block, words);
    malloc.free(block);
  }
}

/// Clears [words] words. Dart fills native memory one element at a time, so
/// clearing it as bytes would take longer than hashing it.
void _wipe(Pointer<Uint64> block, int words) =>
    block.asTypedList(words).fillRange(0, words, 0);

// Relay's wasm link stub: the wasi-sdk's libc++ references clock_time_get (the rules read no
// clocks; nothing calls it), and the verifier must import nothing. Defining the symbol here
// keeps the module import-free without touching the shared SDK's abi.cpp.
extern "C" int __imported_wasi_snapshot_preview1_clock_time_get(int, long long, long long*) { return 0; }
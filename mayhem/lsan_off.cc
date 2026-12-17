// Leak detection off for every fuzz and standalone binary (ASan and UBSan stay on).
extern "C" int __lsan_is_turned_off() { return 1; }

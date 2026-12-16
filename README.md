# libulid

![Linux build badge](https://github.com/marcomagdy/ulid/actions/workflows/cmake.yml/badge.svg)
![CodeQL badge](https://github.com/marcomagdy/ulid/actions/workflows/codeql.yml/badge.svg)

Lightweight [`ulid`](https://github.com/ulid/spec) implementation in C++ suitable for embedded environments:

1. No dynamic allocations
1. No C++ Exceptions
1. Thread-safe and lock-free: each thread has its own random number generator, so generation scales with threads
1. Faster than Rust's [`ulid`](https://crates.io/crates/ulid) crate (see [Performance](#performance))

## Installation

- Copy  `ulid.cpp` and `ulid.h` files to your project. That's it.

- You can also build it from source and install it via CMake.

```shell
$ cmake -B build -DCMAKE_BUILD_TYPE=Release
$ cmake --build build
$ cmake --install build
```



## API

No dynamic allocation:
```cpp
  char ulid_str[27]; // 26 characters + null terminator
  ulid::generate(ulid_str);
  printf("%s\n", ulid_str); // ulid_str is null-terminated
```

Simple API:
```cpp
  std::string unique = ulid::generate().str();
```

Decode a ULID string back to bytes:
```cpp
  const char some_ulid[] = "01GF428XRREWQWJHXRRGNN99NV";
  std::optional<ulid::ulid_t> bits = ulid::from_str(some_ulid); // std::nullopt if invalid
```

## Performance

Compared with [`ulid`](https://crates.io/crates/ulid) 3.0.0, the most popular Rust crate for ULIDs.
Nanoseconds per operation, lower is better.

| Operation                           | libulid | Rust `ulid` |
|-------------------------------------|--------:|------------:|
| Generate (binary)                   |  **38** |          57 |
| Generate into a string buffer       |  **44** |          56 |
| Generate, 4 threads (wall time/ID)  |  **10** |          13 |
| Encode to string                    |  **21** |          29 |
| Decode a valid string               |  **13** |          15 |
| Reject an invalid string            |     8.3 |         8.5 |

Setup: clang 18 at `-O3` against rustc 1.97 in release mode, on a 4-core Intel Xeon (2.1 GHz) VM, December 2026.
C++ used Google Benchmark, Rust used Criterion, and the threaded test used the same hand-written loop in both.
About 29 ns of each generate is reading the system clock.

Caveats:

- Built with GCC 13, decoding is slower (about 22 ns), and Rust wins that row.
- The Rust crate uses a cryptographically secure random number generator (ChaCha). libulid uses xorshift64\*, which is
  fast but predictable. Don't use libulid's ULIDs where they must be hard to guess.


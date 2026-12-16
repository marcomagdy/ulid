# libulid

![Linux build badge](https://github.com/marcomagdy/ulid/actions/workflows/cmake.yml/badge.svg)
![CodeQL badge](https://github.com/marcomagdy/ulid/actions/workflows/codeql.yml/badge.svg)

Lightweight [`ulid`](https://github.com/ulid/spec) implementation in C++ suitable for embedded environments:

1. No dynamic allocations, unless you ask for a `std::string`
1. No C++ Exceptions
1. Thread-safe and lock-free: each thread has its own random number generator, so generation scales with threads
1. Fast: 35 million ULIDs per second per thread on macOS, measured on a MacBook Pro M1 Max
1. Generates ULIDs faster than Rust's [`ulid`](https://crates.io/crates/ulid) crate (see [Performance](#performance))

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

Encode an existing ULID, with or without allocating:
```cpp
  ulid::ulid_t id = ulid::generate();
  char buffer[27];
  id.str(buffer);               // no allocation, null-terminated
  std::string text = id.str();  // allocates
```

Decode a ULID string back to bytes:
```cpp
  const char some_ulid[] = "01GF428XRREWQWJHXRRGNN99NV";
  std::optional<ulid::ulid_t> bits = ulid::from_str(some_ulid); // std::nullopt if invalid
```

## Performance

Compared with [`ulid-c`](https://github.com/skeeto/ulid-c) and Rust's [`ulid`](https://crates.io/crates/ulid) 3.0.0.
Nanoseconds per operation, lower is better. Bold marks the fastest, including ties within 3%.

**Linux, GCC 14**

| Operation                     |  libulid | ulid-c (monotonic) | ulid-c (relaxed) | Rust `ulid` |
|-------------------------------|---------:|-------------------:|-----------------:|------------:|
| Generate into a buffer        |       17 |             **13** |               32 |          45 |
| Generate, 4 threads           |      4.9 |            **3.5** |              8.5 |          12 |
| Encode into a buffer          |  **5.5** |                8.7 |              8.7 |         8.3 |
| Decode a valid string         |       14 |                 17 |               17 |      **10** |
| Reject, bad last character    | **10.2** |           **10.5** |         **10.5** |        10.6 |
| Reject, bad second character  |       10 |            **1.6** |          **1.6** |     **1.6** |

**Linux, clang 15**

| Operation                     | libulid | ulid-c (monotonic) | ulid-c (relaxed) | Rust `ulid` |
|-------------------------------|--------:|-------------------:|-----------------:|------------:|
| Generate into a buffer        |      20 |             **13** |               28 |          45 |
| Generate, 4 threads           |     5.7 |            **3.5** |              7.3 |          12 |
| Encode into a buffer          | **6.8** |                8.7 |              8.7 |         8.3 |
| Decode a valid string         | **9.5** |                 14 |               14 |         9.9 |
| Reject, bad last character    |     9.1 |            **5.9** |          **5.9** |          10 |
| Reject, bad second character  |     9.2 |            **1.6** |          **1.6** |     **1.6** |

**macOS, Apple clang 21**

| Operation                     | libulid | ulid-c (monotonic) | ulid-c (relaxed) | Rust `ulid` |
|-------------------------------|--------:|-------------------:|-----------------:|------------:|
| Generate into a buffer        |      28 |             **22** |               30 |          40 |
| Generate, 4 threads           |     7.5 |            **6.2** |              8.3 |          11 |
| Encode into a buffer          | **7.9** |                8.4 |              8.4 |          11 |
| Decode a valid string         | **9.8** |                 14 |               14 |     **9.7** |
| Reject, bad last character    |      10 |            **5.8** |          **5.8** |         9.7 |
| Reject, bad second character  |      10 |            **1.6** |          **1.6** |         1.7 |

Setup: MacBook Pro M1 Max, December 2026. Linux ran in a 4-CPU arm64 Docker VM on the same machine. One harness timed
all three libraries: C and C++ at `-O3`, Rust with the default release profile (rustc 1.100), no link-time optimization.
Each figure is the median of 41 trials, averaged over at least two runs. Threaded rows are wall time per ULID.

The Linux kernel ticked at 1000 Hz. On kernels with a slower tick, libulid switches to a more precise clock to keep
timestamps accurate, and generating takes about 40 ns.

The libraries don't all do the same work:

- **Sort order:** ulid-c's default monotonic mode increments the previous ULID within the same millisecond, as the ULID
  spec describes. That keeps ULIDs in order and is faster. libulid has no such mode. ulid-c's relaxed mode draws fresh
  random bits for every ULID, as libulid does. The mode only affects generation.
- **Randomness:** libulid uses xorshift64\*, which is fast but predictable. Don't use its ULIDs where they must be hard
  to guess.
- **Validation:** libulid always checks all 26 characters. The others stop at the first bad one. libulid and ulid-c
  reject strings that overflow 128 bits, as the spec requires. The Rust crate accepts them.

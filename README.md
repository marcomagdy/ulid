# libulid

![Linux build badge](https://github.com/marcomagdy/ulid/actions/workflows/cmake.yml/badge.svg)
![CodeQL badge](https://github.com/marcomagdy/ulid/actions/workflows/codeql.yml/badge.svg)

Lightweight [`ulid`](https://github.com/ulid/spec) implementation in C++ suitable for embedded environments:

1. No dynamic allocations, unless you ask for a `std::string`
1. No C++ Exceptions
1. Thread-safe and lock-free: each thread has its own random number generator, so generation scales with threads
1. Sortable: each thread's ULIDs are strictly increasing, even within the same millisecond, as the
   [spec](https://github.com/ulid/spec#monotonicity) describes
1. Fast: over 70 million ULIDs per second per thread on Linux with a 1000 Hz kernel, measured on a MacBook Pro M1 Max
1. Generates ULIDs faster than Rust's [`ulid`](https://crates.io/crates/ulid) crate

## Installation

- Copy  `ulid.cpp` and `ulid.h` files to your project. That's it.

- You can also build it from source and install it via CMake.

```shell
$ cmake --workflow release   # configure, build and test
$ cmake --install build/release
```

For development, the `debug` preset turns on the address and undefined behavior sanitizers:

```shell
$ cmake --workflow debug
```

These commands need CMake 3.31 or newer. On 3.25 to 3.30, write `--workflow --preset release` instead. With an older
version, run:

```shell
$ cmake -B build -DCMAKE_BUILD_TYPE=Release -DENABLE_SANITIZERS=OFF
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

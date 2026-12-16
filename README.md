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
1. Generates ULIDs faster than Rust's [`ulid`](https://crates.io/crates/ulid) crate (see [Performance](#performance))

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

## Performance

Compared with Rust's [`ulid`](https://crates.io/crates/ulid) 3.0.0, in both of its modes. `Generator` increments within
the same millisecond, as libulid does. `Ulid::generate()` draws fresh random bits every time.
Nanoseconds per operation, lower is better. Bold marks the fastest, including ties within 3%.

**Linux, GCC 14**

| Operation                     | libulid | Rust `Generator` | Rust `Ulid::generate()` |
|-------------------------------|--------:|-----------------:|------------------------:|
| Generate into a buffer        |  **12** |               35 |                      44 |
| Generate, 4 threads           | **3.2** |              9.4 |                      12 |
| Encode into a buffer          | **5.4** |              8.1 |                     8.1 |
| Decode a valid string         | **9.0** |              9.7 |                     9.7 |
| Reject, bad last character    | **6.5** |              9.9 |                     9.9 |
| Reject, bad second character  | **1.6** |          **1.6** |                 **1.6** |

Encoding and decoding don't depend on the mode, so both Rust columns show the same figure.

Setup: 4-CPU arm64 Docker VM on a MacBook Pro M1 Max, December 2026. C++ at `-O3`, Rust with the default release profile
(rustc 1.100), no link-time optimization. Each figure is the median of 41 trials, averaged over repeated runs. Threaded
rows are wall time per ULID.

Results depend on the platform:

- **Kernel tick:** most of the lead in generating comes from reading a cheaper clock, which libulid uses only when the
  kernel ticks at 1000 Hz or faster, as it did here. On slower kernels it switches to a more precise clock to keep
  timestamps accurate. Generating then takes about 33 ns, just ahead of `Generator`.
- **Compiler:** with clang 15, decoding a valid string takes libulid 10.7 ns, behind Rust's 9.7.
- **macOS:** generating takes 24 ns.

The libraries don't all do the same work:

- **Sort order:** libulid and `Generator` keep ULIDs from the same millisecond in order: per thread in libulid, per
  generator in Rust. `Ulid::generate()` leaves them in no particular order.
- **Randomness:** libulid uses xorshift64\*, which is fast but predictable. Don't use its ULIDs where they must be hard
  to guess. Rust's crate uses a cryptographic generator by default.
- **Validation:** libulid rejects strings that overflow 128 bits, as the spec requires. The Rust crate accepts them.

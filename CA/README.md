# Radius-2 cellular automata

Experiments with binary cells on a ring. Each cell's next value depends on itself and its two nearest neighbors on either side.

- [`cagraph/`](cagraph/) builds state-transition graphs and finds cycles in small rings.
- [`carnd/`](carnd/) searches for rules that produce pseudorandom bit streams, using entropy measurements and DiehardC tests.
- [`ca1d-fpga/`](ca1d-fpga/) explores counting bit patterns in hardware with Verilog.
- [`src/`](src/) and [`scripts/`](scripts/) are copies of the corresponding directories in `cagraph/`.

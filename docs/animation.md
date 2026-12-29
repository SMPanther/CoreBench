# CoreBench terminal animation

**Module C · Umer Iqbal**

Build with `make`. For an 8 × 8 grid with four workers, run:

```sh
./bench matrix --size 8 --workers 4 --mode thread --animate
```

Use `--mode process` for forked workers or `--mode all` to watch the three designs in sequence. Omit `--workers` to adapt to your machine. The animated demo defaults to an 8 × 8 matrix and supports sizes 1 through 16.

The board shows the output matrix. A colored diagonal sweep reveals the numerical values for each finished row block. The progress bar counts visible cells. On wider terminals the worker list also shows assigned rows and the CPU observed at completion. Worker and row numbers start at one. Redirected output and small terminals use a compact completion log.

## How to explain it in the viva

After computing its block, the matrix kernel sends the first row index, the CPU number and its actual output values in one atomic pipe write. The display process receives the blocks in arrival order. It animates each block at a readable pace and shows the running cell count. The sweep is a visual replay of a completed block. The final verification line confirms the comparison against the serial result.

For benchmark timings, leave off `--animate`. The normal run uses the existing timer and launches no display process. The animated mode still performs the regular correctness comparison and omits timing data.

```sh
python3 tests/test_animation.py
```

## Merge sort demo

Run the built-in 12-integer example to follow the entire algorithm:

```sh
./bench sort --example --workers 4 --mode thread --animate
```

Each worker starts with its own colored chunk. During its local recursive merges, the lower panel highlights the next value in each sorted input run and appends the smaller one to the output. After the chunks finish, the coordinator merges neighboring runs in rounds. Colors in the result record each value's original worker. Equal values are taken from the left run first.

Use `--mode process` for forked workers. For a different input, use `--count 12 --seed 17` instead of `--example`. The animated sort supports 1–16 integers. The five-million-integer timing run uses ordinary benchmark mode.

The display receives one atomic event per actual merge and per completed worker chunk. It replays the stable merge against the recorded output and checks every value. Redirected output lists the ranges, sorted chunks and final array. The animation is part of Umer’s Module C.

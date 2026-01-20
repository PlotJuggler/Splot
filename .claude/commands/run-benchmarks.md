# Run Benchmarks

Run the benchmark suite and compare against targets from CLAUDE.md.

## Usage
```
/project:run-benchmarks
/project:run-benchmarks --only lines
```

## Instructions

1. **Build benchmarks**:
   ```bash
   cmake --build build --target benchmarks
   ```

2. **Run benchmark suite**:
   ```bash
   ./build/benchmarks/bench_all
   ```

3. **Compare against targets** (from CLAUDE.md):

   | Metric | Target | Actual | Status |
   |--------|--------|--------|--------|
   | Points per curve | 1,000,000+ | ? | |
   | Frame time | <20ms (50 Hz) | ? | |
   | Zoom/pan latency | <20ms | ? | |
   | WASM bundle size | Minimize | ? | |

4. **Report regressions** - If any metric is worse than previous run, flag it

5. **Save results** to `benchmarks/results/YYYY-MM-DD.json` for tracking over time

## Output

Show a clear pass/fail summary with actual numbers vs targets.

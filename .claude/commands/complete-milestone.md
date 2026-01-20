# Complete Milestone

Verify milestone deliverables and prepare for commit.

## Usage
```
/project:complete-milestone M1.3
```

## Instructions

This command enforces the milestone requirements from CLAUDE.md.

### 1. Verify Deliverables Checklist

- [ ] **Documentation**: Check if docs were updated
  - IMPLEMENTATION_PLAN.md tasks marked complete?
  - New docs in `docs/` if required?
  - RESEARCH.md updated with learnings?

- [ ] **Example**: Check `examples/` for new example
  - Does it compile and run?
  - Does it exercise the new functionality?

- [ ] **Benchmark**: Check `benchmarks/` for new benchmark
  - Does it measure the relevant metrics?
  - Are results within targets?

- [ ] **Cleanup**:
  - No dead code or commented-out code?
  - No TODO comments left unaddressed?
  - No compiler warnings?
  - Consistent formatting?

### 2. Run Verification

```bash
# Build
cmake --build build

# Run tests
ctest --test-dir build

# Run benchmarks
./build/benchmarks/bench_all

# Check for warnings
cmake --build build 2>&1 | grep -i warning
```

### 3. Spawn Code Review Agent

Use the code-reviewer subagent to verify changes before committing.

### 4. Update IMPLEMENTATION_PLAN.md

Mark the milestone checkbox as complete (change `[ ]` to `[x]`):
```markdown
| **M1.3** | Line Rendering with AA | [x] |
```

This is in the Summary Milestone Checklist table at the end of the file.

## Output

- Summary of what was verified
- Any issues found
- Ready/not ready for commit

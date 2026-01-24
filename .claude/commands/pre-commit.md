# Pre-Commit Review

Verify code quality before committing. Run after a coding session to catch issues.

## Usage
```
/project:pre-commit
```

## Steps

### 1. Build (RelWithDebInfo, warnings visible)

```bash
cmake --build build -j$(nproc) 2>&1 | grep -i warning
```

If warnings exist, fix them before proceeding.

### 2. Run Tests

```bash
ctest --test-dir build --output-on-failure
```

All tests must pass. If a test fails, fix the code (never the test).

### 3. Check for Cleanup Issues

Scan changed files for:
- `TODO` comments left unaddressed
- Commented-out code blocks
- Debug prints (`printf`, `std::cout` in library code)
- Unused includes

### 4. Spawn Code-Review Agent

Use a code-review subagent to review all staged/unstaged changes:
- Consistency with architecture (`docs/ARCHITECTURE.md`)
- Naming conventions (see `CLAUDE.md`)
- No regressions in existing functionality
- PIMPL used where appropriate for public API

### 5. Report

Summarize:
- Build: clean / N warnings
- Tests: all pass / N failures
- Cleanup: issues found or clean
- Review: approved / issues to fix

Only proceed with commit if everything passes.

# Parallel Work Setup

Create git worktrees for parallel Claude Code sessions on independent milestones.

## Usage
```
/project:parallel-work M1.3 M1.4
```

## Instructions

1. **Verify independence** - Check IMPLEMENTATION_PLAN.md dependency graph to confirm milestones don't depend on each other

2. **Create worktrees** (branches must exist first via `start-milestone`):
   ```bash
   # For each milestone (branch format: m{phase}.{number}-description)
   git worktree add ../splot-m1.3 m1.3-line-rendering
   git worktree add ../splot-m1.4 m1.4-minmax-tree
   ```

3. **Output instructions** for the user:
   ```
   Worktrees created:
   - ../splot-m1.3 → branch m1.3-line-rendering
   - ../splot-m1.4 → branch m1.4-minmax-tree

   To start parallel sessions:
   1. Open new terminal: cd ../splot-m1.3 && claude
   2. Open new terminal: cd ../splot-m1.4 && claude

   Each session is isolated. Commit independently, merge when done.
   ```

4. **Warn about shared resources** if applicable (ports, databases, etc.)

## Cleanup

When parallel work is done:
```bash
git worktree remove ../splot-m1.3
git worktree remove ../splot-m1.4
```

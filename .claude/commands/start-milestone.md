# Start Milestone

Start working on a milestone from IMPLEMENTATION_PLAN.md.

## Usage
```
/project:start-milestone M1.3
```

## Instructions

When starting a milestone:

1. **Read the milestone** from IMPLEMENTATION_PLAN.md
2. **Create a TodoWrite checklist** with all tasks from the milestone
3. **Create the branch** (format: `m{phase}.{number}-description`):
   ```bash
   git checkout -b m1.3-line-rendering
   ```
4. **Verify prerequisites** - Check that dependent milestones are complete
5. **Plan first** - If the milestone is complex, enter plan mode before coding
6. **Remind about deliverables**:
   - Documentation updates needed
   - Example to create in `examples/`
   - Benchmark to create in `benchmarks/`
   - Cleanup checklist

## Output

Confirm the milestone is set up and show:
- Branch name
- Task checklist (from TodoWrite)
- Any blockers or prerequisites not met

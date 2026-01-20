# Explore Codebase

Delegate codebase exploration to a subagent to preserve main context.

## Usage
```
/project:explore-codebase "How does the MinMaxTree handle streaming appends?"
/project:explore-codebase "Find all usages of ScaleMap::transform"
```

## Instructions

**Always use a subagent for exploration** to preserve main conversation context.

1. Spawn an Explore subagent with the query
2. The subagent searches, reads files, and synthesizes an answer
3. Only the summary comes back to main context

## Why This Matters

Exploration can consume significant context:
- Reading multiple files
- Following call chains
- Comparing implementations

By delegating to a subagent, the main conversation stays focused on the current task.

## Example

Instead of:
```
"Read src/minmax_tree.cpp and explain how append works"
```

Do:
```
/project:explore-codebase "Explain the MinMaxTree append algorithm"
```

The subagent will read all necessary files and return a concise summary.

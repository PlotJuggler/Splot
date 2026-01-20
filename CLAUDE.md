# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

**Splot** is a high-performance 2D plotting library being developed to replace Qwt in PlotJuggler. The library must handle **millions of data points at 50 Hz** with GPU acceleration and WebAssembly support.

### Key Requirements

- **Performance**: Millions of points per curve, 50 Hz refresh, streaming data
- **Platforms**: Linux, macOS, Windows, WebAssembly
- **Qt Independence**: Core is Qt-free; Qt is one possible backend
- **Technology**: C++17/20, CMake, Conan

## Architecture Decisions

### Rendering Backend: Sokol

The project uses **Sokol** (https://github.com/floooh/sokol) as the graphics abstraction layer:
- `sokol_gfx.h` - GPU rendering (OpenGL 3.3, WebGL2, Metal, D3D11)
- `sokol_app.h` - Window/context/input
- `sokol_fontstash.h` - Text rendering (uses stb_truetype)

**Why Sokol**: WASM-first design, minimal footprint, simple API, single-header integration.

### Core Optimization Techniques

Based on Datoviz analysis (see `RESEARCH.md` Appendix A), implement:

1. **Min-Max Tree Decimation** - Reduce millions of points to ~2000 vertical lines (one per pixel column)
2. **Fragment Shader Antialiasing** - Analytical AA via distance functions, 100× faster than MSAA
3. **SDF Markers** - Shapes computed in fragment shader, 4 vertices per marker
4. **Dirty Tracking** - Only upload changed data ranges to GPU
5. **Batch Rendering** - One draw call per visual type

### Dependency Stack

| Component | Library |
|-----------|---------|
| Graphics | Sokol |
| Text | sokol_fontstash.h |
| Font parsing | stb_truetype |
| Math | cglm (or custom) |

**Rejected**: NanoVG, Skia, ImPlot (see `RESEARCH.md` Appendix D), bgfx (more complex than needed, see `RESEARCH.md` Final Recommendation)

## Key Documentation

- `PLOT_REQUIREMENTS.md` - Full feature requirements (derived from Qwt usage in PlotJuggler)
- `RESEARCH.md` - Backend research, Datoviz analysis, dependency decisions
- `IMPLEMENTATION_PLAN.md` - Detailed milestone plan with tasks and acceptance criteria

## Implementation Phases

1. **Foundation**: Sokol integration, line rendering with fragment shader AA, Min-Max Tree
2. **Core Visuals**: SDF markers, text, axis system, grid
3. **Interaction**: Pan/zoom, mouse tracking, rectangle zoom
4. **Polish**: Legend, export (PNG/SVG), Qt backend
5. **Optimization**: Streaming support, dirty tracking, multi-curve batching

## Milestone Requirements

Each milestone must include (when applicable):

| Deliverable | Description |
|-------------|-------------|
| **Documentation** | Update RESEARCH.md, PLOT_REQUIREMENTS.md, or add implementation notes. Mark completed items, document deviations from plan. |
| **Examples** | Runnable demos in `examples/` that exercise the new functionality. Must compile and run on at least one platform. |
| **Benchmarks** | Performance measurements in `benchmarks/`. Track points rendered, frame time, memory usage. Compare against targets (1M points @ 50Hz). |
| **Cleanup** | Remove dead code, TODOs addressed or documented, consistent formatting, no compiler warnings. |

### Benchmark Targets

| Metric | Target |
|--------|--------|
| Points per curve | 1,000,000+ |
| Frame time | <20ms (50 Hz) |
| Zoom/pan latency | <20ms |
| WASM bundle size | Minimize (Sokol helps here) |

## Workflow Rules

### Commit Process

When the user says "commit", do NOT commit directly. Instead:

1. **Spawn a code-review agent** to review all staged/unstaged changes
2. The reviewer checks: code quality, consistency with architecture, no regressions, documentation updated
3. **Only commit if the reviewer approves**
4. If the reviewer finds issues, fix them first, then re-review

---

## Meta-Optimization: Effective Claude Code Usage

Best practices for working efficiently on this project with Claude Code.

### Planning First

- **Always plan before coding**. Use plan mode (shift+tab twice) for complex tasks
- Time invested in planning saves ~3x in follow-up corrections
- For multi-step milestones, create a checklist with TodoWrite before starting

### Context Management

- **One chat ≈ one task**. Use `/clear` between different tasks
- Monitor context with `/context` command - don't wait until hitting 0%
- Use `/compact` strategically to preserve important context
- Delegate exploratory work to subagents to preserve main context

### Parallel Development with Git Worktrees

For working on multiple milestones simultaneously:

```bash
# Create isolated worktrees for parallel Claude sessions
git worktree add ../splot-m1.3-lines m1.3-line-rendering
git worktree add ../splot-m1.4-minmax m1.4-minmax-tree

# Each worktree gets its own Claude Code session
# Changes don't interfere with each other
```

**When to parallelize:**
- Independent milestones (e.g., M1.3 Line Rendering + M1.4 MinMax Tree)
- Writing code + writing tests (separate agents)
- Implementation + documentation

**When NOT to parallelize:**
- Tasks with dependencies (e.g., M2.2 depends on M1.3)
- Shared files that would cause merge conflicts

### Subagent Strategy

Use subagents to preserve main context:

| Task Type | Subagent? | Reason |
|-----------|-----------|--------|
| Code exploration | ✅ Yes | Keeps exploration out of main context |
| Code review | ✅ Yes | Independent verification |
| Research/web search | ✅ Yes | Large context, single result needed |
| Implementation | ❌ No | Needs full project context |
| Debugging | ❌ No | Iterative, needs history |

**Example subagent delegation:**
```
"Use a subagent to research WebGL2 line rendering techniques and summarize the best approach"
"Spawn a code-review subagent to verify the MinMaxTree implementation is correct"
```

### Test-Driven Development

For this project, TDD is especially valuable:

1. **Write benchmark first** - Define performance target (e.g., 1M points < 20ms)
2. **Write failing test** - Test the interface before implementation
3. **Implement** - Let Claude write code to pass tests
4. **Verify behavior, not code** - Trust tests over code review

### Verification Strategy

| Component | Verification Method |
|-----------|-------------------|
| Rendering | Visual inspection (screenshot comparison) |
| Performance | Benchmark suite (automated) |
| Data structures | Unit tests |
| Interaction | Manual testing + integration tests |

### Built-in Commands

| Command | When to Use |
|---------|-------------|
| `/clear` | Between tasks, after completing a milestone |
| `/compact` | When context is filling up mid-task |
| `/context` | Check remaining context capacity |
| `TodoWrite` | Track multi-step tasks, don't lose items |

### Project Commands (in `.claude/commands/`)

| Command | Purpose |
|---------|---------|
| `/project:start-milestone M1.3` | Set up branch, create task checklist, verify prerequisites |
| `/project:complete-milestone M1.3` | Verify deliverables, run tests, prepare for commit |
| `/project:parallel-work M1.3 M1.4` | Create git worktrees for parallel Claude sessions |
| `/project:run-benchmarks` | Run benchmarks, compare against targets |
| `/project:explore-codebase "query"` | Delegate exploration to subagent (preserves context) |

### Session Naming

When resuming sessions, use descriptive names:
- `splot-m1.3-line-aa` (milestone + feature)
- `splot-debug-webgl-artifacts` (purpose)
- `splot-benchmark-optimization` (activity)

## Reference Code

The `datoviz-analysis/` directory contains a cloned copy of Datoviz for studying high-performance GPU visualization techniques. Key files:
- `src/alloc.c` - Slab allocator pattern
- `src/scene/dual.c` - CPU-GPU sync with dirty tracking
- `include/datoviz/scene/glsl/antialias.glsl` - Fragment shader AA
- `include/datoviz/scene/glsl/markers.glsl` - SDF marker shapes

# SPH Fluid Simulation

A real-time 2D fluid simulation using **Smoothed Particle Hydrodynamics (SPH)**, written in C++ and OpenGL. The whole simulation step runs on the GPU in compute shaders, including the neighbour search, and the particles are never read back to the CPU.

- Thousands of particles simulated in real time
- Fully GPU-based pipeline: spatial grid built with a counting sort and a parallel prefix sum
- Interactive: pull and push the fluid with the mouse
- Four render modes you can switch between at runtime, from plain balls to a water-like surface

## How the simulation works

Every particle carries a position and a velocity. Each step is a chain of compute shader passes in `Resources/Shaders/Compute`, driven by `Simulation.cpp`:

```
clear cell counts
   |
predict.glsl   apply gravity and mouse forces, predict the position, count the particle into its grid cell
   |
scan.glsl      prefix sum over the cell counts, which gives the start index of every cell
   |
reorder.glsl   scatter particles into cell order
   |
density.glsl   density and near density of every particle
   |
solve.glsl     pressure and viscosity forces, integration, boundary collisions
```

### Neighbour search

SPH needs every particle's neighbours within the smoothing radius, and checking all pairs is O(n²). Instead the domain is split into a uniform grid, and the search is built from a few GPU-friendly parts:

- **Counting sort on the GPU.** Each particle atomically increments the counter of its cell (`atomicAdd`) and keeps the slot it received. A **three-pass prefix sum** in shared memory (scan every block of 256 cells, scan the block totals, add the offsets back) turns the counts into cell start indices. A reorder pass then scatters the particles into cell order.
- **Contiguous row lookups.** Cells are stored row by row, so the cells of one grid row in the 3x3 neighbourhood hold one contiguous range of the sorted array. A particle therefore reads three ranges instead of nine separate cell lookups.
- **Cache-friendly layout.** Position and velocity are packed into a single `vec4` for the sorted copy, so a neighbour needs one read. The solver writes its results back at the sorted index, which means the main buffers are re-sorted into cell order every step and the next step gets better memory locality for free.
- **Adjustable cell size.** The grid can use 1 or 2 cells per smoothing radius (`CellsPerRadius`). The physics is identical, but the speed trade-off differs per GPU.

### Fluid model

The model follows the common density-based SPH formulation with a few additions for stability.

- **Density.** `ρ = Σ (h − r)²`, normalised by `6 / (πh⁴)` for 2D. A second **near density**, `Σ (h − r)³` normalised by `10 / (πh⁵)`, is computed too. It drives a short-range repulsion that stops particles from clumping together.
- **Pressure.** Pressure comes from the equation of state `P = k (ρ − ρ₀)`. The force uses the **symmetrised pressure** `(Pᵢ + Pⱼ) / 2` so that equal and opposite forces act between a pair, and it uses the kernel gradient divided by the densities. Near pressure is applied the same way with the near-density kernel.
- **Viscosity.** Each particle is pulled toward the velocity of its neighbours using a `(h² − r²)³` smoothing kernel, which gives the fluid cohesion and damps noise.
- **Predicted positions.** Neighbours, densities and forces are computed from positions projected slightly ahead along the velocity (`1/120 s`). This reduces the jitter and the delay in the pressure response that plain explicit SPH suffers from.
- **Density caching.** Densities get their own pass, because the pressure force needs the density of the neighbours as well as the particle's own. Pressure and viscosity are then accumulated in **one neighbour loop**.
- **Integration.** Semi-implicit Euler: velocity is updated from the forces, then position from the new velocity. Boundary collisions clamp the particle to the box and reflect the velocity with damping.
- **Mouse interaction.** Within a radius of the cursor, a force pulls particles in or pushes them away, with falloff toward the edge. When pulling, gravity is blended out near the centre so particles can be lifted.

### Parameters

All tunables are in [`include/Simulation.hpp`](include/Simulation.hpp) and are passed to the shaders as uniforms.

| Parameter | Value | Role |
|---|---|---|
| `Gravity` | 12 | constant downward acceleration |
| `SmoothingRadius` | 0.35 | kernel radius `h` |
| `RestDensity` | 30 | target density `ρ₀` (particles per unit area) |
| `Pressure` / `NearPressure` | 500 / 18 | stiffness of the pressure and near-pressure terms |
| `Viscosity` | 0.06 | strength of the velocity smoothing |
| `PredictionFactor` | 1/120 | how far ahead positions are predicted |
| `Damping` | 0.95 | velocity kept after hitting a wall |
| `InteractionRadius` / `InteractionStrength` | 3 / 90 | mouse force |

Distances are in world units, and `SimScale` converts them to pixels (80 px per unit).

### Notes

- The domain is a 2D box that matches the window and resizes with it. The grid is rebuilt to cover it and is capped at 65,535 cells, which is what the prefix sum handles.
- One solver step runs per frame using the frame time.

## Rendering

Rendering is separate from the simulation and reads particle positions straight from the GPU buffer. There are four modes, which can be switched while running:

1. **Simple** draws plain circles.
2. **Debug** colours each circle by its speed using a gradient.
3. **Water (balanced)** splats the particles into a density texture, cuts a smooth surface out of it, and shades it as water (refraction, reflection, foam) over a tiled background.
4. **Water (max quality)** is the same surface with extra effects, such as caustics and ripples, at a higher cost.

## Controls

| Input | Action |
|---|---|
| `Enter` | start or pause the simulation (it starts paused) |
| Left mouse | pull particles toward the cursor |
| Right mouse | push particles away |
| `1` - `4` | choose a render mode |
| `Tab` | cycle render modes |
| `F11` | toggle fullscreen |
| `Esc` | quit |

## Project structure

```
src/
  Simulation.cpp      GPU buffers, grid setup and the per-step dispatch order
  FluidRenderer.cpp   the four render modes
  Application.cpp     window, input, main loop
include/              headers, with all simulation constants in Simulation.hpp
Resources/Shaders/
  Compute/            predict, scan, reorder, density, solve
  *.glsl              rendering shaders
```

## Requirements

- A GPU and driver with **OpenGL 4.6** (compute shaders and shader storage buffers are required)
- A C++20 compiler
- [GLFW](https://www.glfw.org/), [GLEW](https://glew.sourceforge.net/) and [GLM](https://github.com/g-truc/glm)
- [GLIM](https://github.com/Krishiv00/GLIM), a small OpenGL framework I wrote, used for the window, shaders, buffers and input

The shaders are loaded with relative paths, so run the executable from the directory that contains `Resources/`.

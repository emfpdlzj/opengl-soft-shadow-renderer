# Soft Shadow Renderer

OpenGL 4.1 renderer focused on real-time shadow mapping and Poisson disk soft shadows.  
This project is a cleaned-up portfolio version of a computer graphics practice series, reduced to the final renderer and packaged as a standalone CMake project.

## Highlights

- Orbit camera with mouse drag and wheel zoom
- GLSL vertex and fragment shaders
- Diffuse texture mapping and bump mapping
- Offscreen framebuffer shadow map pass
- Gamma correction
- Poisson disk sampling for softer shadow edges

## Preview

| Depth Buffer | Phong + Specular |
| --- | --- |
| ![Depth buffer](docs/images/depth-buffer.png) | ![Phong specular](docs/images/phong-specular.png) |

| Basic Shadow | Soft Shadow |
| --- | --- |
| ![Basic shadow](docs/images/basic-shadow.png) | ![Soft shadow](docs/images/soft-shadow.png) |

## Project Structure

```text
assets/      Mesh and texture assets
docs/        Portfolio preview images
shaders/     GLSL shader programs
src/         C++ OpenGL renderer source
```

## Build

Requirements:

- macOS with OpenGL 4.1 support
- CMake 3.16+
- GLFW
- GLM

With Homebrew:

```bash
brew install cmake glfw glm
cmake -S . -B build
cmake --build build
./build/soft-shadow-renderer
```

Controls:

- Left mouse drag: orbit camera
- Mouse wheel: zoom

## Implementation Notes

The renderer performs a shadow pass into an offscreen framebuffer, then samples the generated shadow texture during the main render pass. The fragment shader uses randomized Poisson disk offsets to approximate soft shadow edges while keeping the implementation compact and readable.

Before publishing the repository publicly, verify the license of the included mesh and texture assets.

# RayForge

**A physically-based ray tracer in C++17, written from scratch with zero dependencies** — no graphics libraries, no image libraries, not even zlib. The PNG encoder, the BVH acceleration structure, the deterministic RNG, and the test harness are all hand-rolled in this repo.

![RayForge showcase render: glass, matte, and gold spheres on a checkerboard ground](docs/showcase.png)

*Rendered by RayForge itself: 960×540, 128 samples/pixel, 16 bounces, seed 42. The center sphere is glass (refraction + Fresnel reflection), the right is polished gold metal, the left is matte diffuse. Note the inverted scene inside the glass sphere — that is real refraction through two surfaces, not a texture.*

![RayForge field render: hundreds of small spheres with depth of field](docs/field.png)

*Second preset: ~480 randomly placed spheres (seeded layout) behind a BVH, thin-lens camera giving real depth of field — foreground spheres blur, the focal plane stays sharp.*

## Run the demo

```bash
make            # builds ./rayforge (g++ -O3, C++17)
./rayforge --scene showcase --width 960 --samples 128 --depth 16 --out docs/showcase.png
./rayforge --scene field    --width 960 --samples 64  --depth 12 --out docs/field.png
# or simply: make demo
```

Every run prints its own stats, e.g. `rendered 149046308 rays in 27.7s (5371063 rays/sec)`.

Options: `--scene showcase|field`, `--width`, `--height`, `--samples` (per pixel), `--depth` (max bounces), `--threads` (0 = auto), `--seed`, `--out` (`.png` or `.ppm`). CMake works too: `cmake -S . -B build && cmake --build build`.

## What's inside

- **Geometry** — spheres (analytic quadratic intersection) and an infinite ground plane, behind a common `Hittable` interface.
- **Materials** — Lambertian diffuse, checkerboard diffuse, metal with adjustable fuzz (blurred reflection), and glass dielectric with Snell's-law refraction, total internal reflection, and Schlick's Fresnel approximation deciding reflect-vs-refract per ray.
- **Path tracing** — rays bounce recursively (default up to 12–16 deep), multiplying surface colors along the path; rays that escape hit a sky gradient, which is the scene's only light source. Soft shadows, color bleeding, and mirror reflections all fall out of this one rule.
- **Antialiasing** — each pixel averages many jittered samples (64–128 in the demos).
- **Thin-lens camera** — rays start on a lens disk and converge on the focal plane, producing real depth of field. Aperture 0 = pinhole.
- **Gamma correction** — linear-light values are square-rooted before writing, matching how displays expect pixel values.
- **BVH acceleration** — a bounding-volume hierarchy (median split along the longest centroid axis) so a ray tests O(log n) boxes instead of every sphere.
- **Multithreaded tile rendering** — 32×32 tiles handed out through an atomic counter; no locks in the hot path, automatic load balancing.
- **Deterministic output** — a hand-rolled SplitMix64 RNG seeded per (pixel, sample), so the image is **bit-identical for any thread count** and across runs with the same seed. Verified in the test suite and by `cmp` on 1-thread vs 4-thread PNGs.
- **Hand-rolled PNG encoder** — signature, IHDR/IDAT/IEND chunks, CRC32 and Adler32 implemented from scratch, pixel data as stored (uncompressed) DEFLATE blocks. Also writes binary PPM.

## How it works, in plain terms

For each pixel, RayForge fires many rays from the camera into the scene. Each ray asks: *what do I hit first, and what is that surface made of?* Matte surfaces scatter the ray in a random direction biased toward the surface normal. Metal reflects it like a mirror (fuzz blurs the reflection). Glass either bends it through the surface — Snell's law says by how much — or reflects it, with the Fresnel equations saying how likely each is at that angle; look at glass nearly edge-on and it turns mirror-like, which is why the rim of the glass sphere reflects the checkerboard. The ray keeps bouncing, its color multiplied by every surface it touches, until it escapes to the sky and picks up the sky's color. Averaging many such paths per pixel is what makes the image converge from noise to clean — that averaging *is* the physics of light transport, approximated by Monte Carlo sampling.

Two details that matter more than they look:

- **Shadow acne epsilon.** Scattered rays start exactly on a surface; without a small `t_min = 0.001` they would immediately re-hit the same surface and speckle the image.
- **Gamma.** Light adds up linearly, but screens are not linear. Skipping the square root makes everything look too dark and contrasty; the demos would look wrong even with perfect physics.

## Architecture

```
include/rayforge/
  vec3.hpp       Vec3 / Point3 / Color, dot/cross, reflect, refract (Snell)
  ray.hpp        P(t) = origin + t·direction
  rng.hpp        SplitMix64 RNG + per-sample seed hashing
  aabb.hpp       axis-aligned bounding boxes, slab intersection test
  hittable.hpp   HitRecord, Hittable interface, linear HittableList
  geometry.hpp   Sphere, Plane
  material.hpp   Lambertian, Checker, Metal, Dielectric, Schlick Fresnel
  bvh.hpp        bounding-volume hierarchy over the spheres
  camera.hpp     thin-lens camera (depth of field)
  scene.hpp      showcase + field presets
  renderer.hpp   recursive path tracing, tile-parallel render loop
  image.hpp      PPM writer + from-scratch PNG encoder
src/main.cpp     CLI
tests/           hand-rolled test harness (zero deps)
```

Header-only by design: one translation unit, fast to build, easy to read top-to-bottom. The ground plane deliberately lives *outside* the BVH — an infinite plane's bounding box would contain everything and defeat the acceleration structure.

## Benchmarks (measured, not estimated)

Machine: shared cloud VM (AMD EPYC host, 4 vCPUs visible, CPU quota well below that, other workloads running), g++ 13.3 `-O3`. Absolute numbers will be much better on a real multicore desktop; the ratios and ray counts are the point.

| Render | Rays traced | Time | Rays/sec |
|---|---|---|---|
| showcase 960×540, 64 spp, depth 12, 1 thread | 74.3M | 12.7s | 5.87M |
| showcase 960×540, 128 spp, depth 16, 1 thread (hero image) | 149.0M | 27.7s | 5.37M |
| field 960×540, 64 spp, depth 12, 1 thread (~480 spheres, BVH) | 89.5M | 42.9s | 2.09M |

Honest note on threads: on this quota-limited VM, 2 and 4 threads measured *slower* than 1 (15.9s / 20.3s for the first row) because the extra threads mostly contend for the same throttled CPU. The tile renderer is still the right design — it is lock-free and load-balancing, and the output is bit-identical at any thread count — but I am not going to claim a speedup I did not measure. On an unthrottled multicore machine it should scale close to linearly, since tiles are independent.

## Tradeoffs I chose deliberately

- **Stored DEFLATE blocks instead of real compression.** The PNG encoder stays small, correct, and dependency-free; the cost is file size (~1.5 MB for 960×540 instead of a few hundred KB). Every PNG decoder reads stored blocks — verified by decoding the output with Pillow and matching pixels against the PPM render exactly.
- **Median-split BVH instead of SAH.** Median split guarantees a balanced tree with simple code. A surface-area-heuristic build would produce a better tree for clustered scenes; it is the first upgrade I would make.
- **`shared_ptr` scene graph.** Clear ownership and simple code, at some allocation/indirection cost. A production renderer would use flat arrays and indices.
- **Recursive path tracing, one scattered ray per hit.** Simple and unbiased; no explicit light sampling, so scenes are lit only by the sky gradient.
- **Double precision everywhere.** Slower than float, but intersection math stays robust and results are reproducible.

## Limitations

- Only spheres and one plane; no triangles/meshes, textures, or emissive lights yet.
- No importance sampling / multiple importance sampling, so small bright lights would converge slowly.
- PNG files are uncompressed (see tradeoffs above).
- No denoising — cleanliness comes from sample count alone.

## Tests

```bash
make test    # unit + property tests
make asan    # same suite under AddressSanitizer + UBSan
```

The suite covers vector math, ray–sphere and ray–plane intersection (including from inside and t-interval clipping), Snell's law and Schlick reflectance values, total internal reflection, material scattering behavior, AABB slab tests, **BVH vs brute-force equivalence** (tens of thousands of random rays over random scenes must return identical closest hits), camera/lens behavior, CRC32/Adler32 known vectors, PNG structure, and **deterministic rendering** (same seed → identical pixels at 1 and 4 threads; different seed → different image). CI runs the CMake build, the tests, a smoke render, and the sanitizer job on every push.

## What this demonstrates (JD mapping)

- **C++ / systems:** modern C++17, RAII and smart-pointer ownership, header-only library design, `std::thread` + atomics with a lock-free work queue, deterministic concurrency (thread-count-invariant output), CMake + Makefile + GitHub Actions CI, ASan/UBSan hygiene.
- **Graphics / math:** ray–object intersection, Snell's law, Fresnel reflectance, Monte Carlo path tracing, thin-lens camera model, gamma/color pipeline, BVH spatial acceleration.
- **Engineering judgment:** zero-dependency constraint honored end-to-end (including writing a PNG encoder rather than linking libpng), property-style testing of the BVH against a brute-force oracle, honest benchmarking with the machine and caveats stated.

## License

MIT — see [LICENSE](LICENSE).

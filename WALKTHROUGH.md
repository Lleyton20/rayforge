# RayForge — Walkthrough

How to explain this project in an interview, file by file and idea by idea.

## The 30-second pitch

"RayForge is a physically-based ray tracer I wrote from scratch in C++17 with zero dependencies. It path-traces scenes with diffuse, metal, and glass materials — real refraction with Snell's law and Fresnel reflection — accelerated by a BVH, rendered in parallel tiles across threads, and it writes PNGs with an encoder I wrote myself, including CRC32, Adler32, and the DEFLATE stream. Output is deterministic: same seed, bit-identical image at any thread count."

## The one-paragraph version of how rendering works

For each pixel I average many samples. Each sample is a ray from a thin-lens camera through a jittered point in the pixel. The ray finds its closest hit; the material decides how it scatters — diffuse scatters randomly around the normal, metal reflects, glass refracts or reflects by Fresnel probability. The ray recurses, multiplying colors, until it escapes to the sky gradient or hits the bounce limit. That recursion is in `ray_color` in `renderer.hpp`, and it is the whole renderer — everything else is geometry, materials, and acceleration feeding it.

## File map

- `vec3.hpp` — one `Vec3` type aliased as `Point3` and `Color`, because the algebra is identical. `reflect` and `refract` live here; refract is Snell's law decomposed into perpendicular/parallel components.
- `rng.hpp` — SplitMix64. I wrote my own because `<random>` distributions differ across standard libraries, which would break reproducibility. `hash_seed` mixes (seed, x, y, sample) so every sample has an independent stream.
- `geometry.hpp` — sphere intersection is the quadratic formula with the half-b simplification; plane is one dot-product division. Both fill a `HitRecord` with point, normal, t, front/back face, and material.
- `material.hpp` — the `scatter` interface: given an incoming ray and hit, produce a scattered ray and attenuation, or absorb. Dielectric is the interesting one (below).
- `bvh.hpp` — median-split BVH over AABBs.
- `camera.hpp` — thin-lens model: origin jittered on a disk of radius aperture/2, aimed through the focal plane.
- `renderer.hpp` — tile-parallel render loop + `ray_color` recursion + gamma.
- `image.hpp` — PPM and the from-scratch PNG encoder.
- `scene.hpp` — two presets; the field scene's ~480 spheres are placed by the seeded RNG so the layout is identical every run.

## Questions I expect, and honest answers

**Why does glass sometimes reflect and sometimes refract?**
Fresnel reflectance: at normal incidence glass reflects about 4% of light; at grazing angles nearly 100%. I use Schlick's approximation, `r0 + (1-r0)(1-cosθ)^5` with `r0 = ((1-eta)/(1+eta))²`, and pick reflect vs refract probabilistically per ray. Over many samples the probabilities become the correct brightness split. If `eta·sinθ > 1` refraction is impossible — total internal reflection — and it always reflects; that case has a dedicated test.

**How do you know the BVH is correct?**
Property test: build random scenes of 300 spheres, fire 20,000 random rays per seed, and require the BVH's closest hit (t and point) to match brute force exactly, for several seeds. A BVH bug — wrong box, wrong split, bad t-narrowing — shows up as a mismatch immediately.

**Why is the output identical across thread counts?**
Because randomness is seeded per (pixel, sample), not per thread or per tile. Which thread computes a pixel cannot change its samples. The test suite renders at 1 and 4 threads and compares bytes; I also verified the PNG files with `cmp`.

**Why stored DEFLATE blocks in the PNG?**
Zero dependencies was the constraint, and stored blocks are a legal, simple subset of DEFLATE: header byte, length, ones'-complement length, raw bytes. I still had to implement chunk framing, CRC32, Adler32, and the zlib wrapper correctly — and I verified by decoding with Pillow and pixel-matching against the PPM output. The tradeoff is file size, which I state in the README. Real fixed-Huffman compression is a contained upgrade to `image.hpp` if size ever matters.

**What is the 0.001 epsilon for?**
Shadow acne. A scattered ray starts exactly on the surface it bounced from; floating-point error can make it re-hit that surface at t≈0, speckling the image. Ignoring hits closer than 0.001 fixes it.

**Why gamma correction?**
The tracer computes linear light; displays and image formats expect gamma-encoded values. Square-rooting before writing is the gamma-2 approximation. Without it the image looks far too dark even though the physics is right.

**Median split vs SAH?**
Median split guarantees balance and is simple; SAH (surface area heuristic) builds a better tree by minimizing expected traversal cost, at the price of a more complex build. For uniformly distributed spheres median is fine; SAH is the first upgrade I'd make, and I can explain the cost model: `C = C_trav + (A_left/A_parent)·n_left·C_isect + ...`.

**Where does time go / how would you speed it up?**
Intersection and scatter dominate. Next steps in order: SAH BVH, flat object arrays instead of `shared_ptr` indirection, float instead of double, then SIMD packet traversal. Also explicit light sampling with MIS would cut the samples needed per pixel, which beats raw ray throughput.

**Why is multithreading not faster in your benchmark?**
Because I measured on a shared, CPU-quota-limited VM where extra threads contend for throttled CPU — 4 threads measured slower than 1, and I published those numbers instead of hiding them. The design (independent tiles, atomic queue, no locks) is what scales on real multicore hardware; the determinism guarantee holds regardless.

**What would you add next?**
Triangles with Möller–Trumbore intersection (then OBJ loading), emissive materials + explicit light sampling, textures, and a SAH BVH. In that order, because lights change the sampling strategy, which is the deepest change.

## Numbers to have ready

- Hero render: 960×540, 128 spp, depth 16 → 149M rays, 27.7s single-threaded on the shared VM (~5.4M rays/sec).
- Field scene: ~480 spheres through the BVH, 89.5M rays at 64 spp.
- Schlick reflectance at normal incidence for glass: exactly 0.04 — there's a test asserting it.
- PNG: 960×540 stored-block file is ~1.5 MB; that is the honest cost of no compression.

# Stardust — Roadmap

> A purpose-built Vulkan engine for **one** game. Not a product for other people.
> Incremental, no deadlines. It advances through runnable versions.

**Last revised:** 2026-12-07
**Project language:** English — code, comments, docs, commit messages, branch names, file and
folder names, log strings and asset names. ASCII only in paths and identifiers.

---

## 1. Thesis

Stardust exists because of **motion**. Everything else follows from that.

The game is about people with superpowers. A superpower means the body is constantly subjected
to force: flight, impact, being thrown, falling from height, superhuman strength. Pre-recorded
animation cannot cover that — the combinatorics explode and the player feels the seams. A
physically simulated body covers it by construction.

### The three pillars

| Pillar | What it is | Risk | Cost |
|---|---|---|---|
| **1. Body physics** | Natural human motion, simulated, reactive to force | **Highest** | High |
| **2. Facial expression** | Face driven by mocap, emotion that reads in close-up | Medium | **Highest** |
| **3. Photorealism** | High-quality texture and lighting | Lowest | Medium |

The pillars are the **destination**, not the starting point. They may be years apart.

### The demo scene

A school hallway. A teenager walks down it, sees the girl he loves kissing another boy, is
devastated, and loses control of his power — eye lasers.

What makes this the right demo: when he loses control of his **body**, his head is thrown around
by the simulation, and **the laser's aim becomes emergent from the physics**. The beam sweeps the
hallway wherever the simulation put his head. Run it twice and the scorch trail on the wall is
different.

This cannot be faked with animation. It is the entire argument for the engine, visible in three
seconds to someone who knows nothing about engines.

---

## 2. Engineering principles

1. **Always runnable.** Never leave the tree broken for more than a day. End every session with
   an executable that runs, even if it is worse than before.
2. **No premature generality.** Write it concrete. Extract the abstraction on the **second** use
   case, never the first. Solo engines die of over-engineering, not of ugly code.
3. **No graphics API abstraction layer.** There is only Vulkan. Write Vulkan directly. If a
   second backend ever appears, the interface can be extracted from code that already works.
4. **Invariants right, everything else ugly.** The seven items in section 3 are decided once.
   Everything else is deliberately disposable.
5. **Screenshot everything, from v0.1.** In two years, that folder in chronological order is what
   keeps the project alive — and the best promotional material you will ever have.
6. **Quality before optimization.** Make it beautiful first, fast second. Except in the physics
   tick, where stability is correctness, not performance.

---

## 3. Invariants — expensive to change later

Seven items. None of them is hard. All of them are cheap **now** and surgery later.

| # | Invariant | Why it is expensive later |
|---|---|---|
| 1 | **Space and units** — meters, Y-up, right-handed, reverse-Z | Leaks into every shader, every asset, every matrix |
| 2 | **Linear color + HDR RGBA16F end to end** | Fixing it later means re-authoring all content |
| 3 | **Three clocks** — sim 240 Hz, control 60 Hz, render free, with interpolation | Retrofit hits the whole loop; a changed control rate means retraining |
| 4 | **Bindless** — ✅ settled: core since Vulkan 1.2 | Retrofitting bindless means rewriting the renderer |
| 5 | **Resources by handle, never by pointer** | Unlocks hot reload, streaming and serialization for free |
| 6 | **Asset format versioning from the first format** | Without it, every format change silently breaks existing content |
| 7 | **Skeleton specification** | Locks the policy's action space. Changing it means **retraining from scratch** |

### 3.1 Space and units

| | Value |
|---|---|
| Unit | **meter** |
| Up axis | **Y+** |
| Handedness | **right-handed** |
| Vulkan's flipped Y | solved **once**, in the projection matrix |
| Depth | **reverse-Z**: near=1, far=0, `D32_SFLOAT`, clear to `0.0`, compare `GREATER` |

PhysX is calibrated in SI units — gravity, contact offsets, sleep thresholds and solver
tolerances all assume meters. Physical lighting units (lux, nits) assume meters too. Y-up
right-handed is what glTF uses, and glTF is the import format.

Reverse-Z is **free** and dramatically improves depth precision, because it cancels the
non-linear distribution of the z-buffer against the non-linear distribution of floats. Without
it there is z-fighting at mid distance in a hallway — exactly the demo scene.

### 3.2 Linear color and HDR

- All lighting math in **linear** space
- HDR render target in **RGBA16F**
- Textures: albedo and emissive in **sRGB** formats (hardware converts on read); normal,
  roughness, metallic and AO in **linear UNORM**
- Swapchain in `B8G8R8A8_SRGB` — hardware encodes at the end
- **ACES or AgX** tonemap as the final pass
- Exposure in **EV100**

This is not a feature, it is correctness. Summing light in gamma space is simply wrong.

### 3.3 Three clocks

The invariant is the **structure**, not the numbers.

```
accumulator += min(frameTime, 0.25)      // clamp prevents the spiral of death
while (accumulator >= simDt) {
    if (step % controlDivisor == 0) policy.step()
    physics.step(simDt)
    accumulator -= simDt
    step++
}
alpha = accumulator / simDt
render(lerp(previousState, currentState, alpha))
```

Starting values: **physics 240 Hz**, **control 60 Hz** (divisor 4), render free.

> **Trap:** the **control rate is part of the trained policy's contract.** Train at 30 Hz and run
> at 60 Hz and the policy breaks. The control rate therefore belongs in the skeleton
> specification, next to the DOFs — not in the game loop's configuration.

### 3.4 Bindless — settled

Descriptor indexing is **core since Vulkan 1.2**, and the target is 1.4. One large descriptor set
with arrays of textures and buffers, using `UPDATE_AFTER_BIND`, `PARTIALLY_BOUND` and
`VARIABLE_DESCRIPTOR_COUNT`. A material becomes an index into a buffer, not a set of binds.

### 3.5 Resources by handle

```cpp
template<typename T>
struct Handle { uint32_t index; uint32_t generation; };
```

No system stores a pointer to a resource. It stores a handle and resolves it against the pool.

The `generation` catches use-after-free: free the slot, bump the generation, and any stale handle
is detected instead of reading recycled memory. It unlocks **hot reload** (swap the slot's
contents, every holder stays correct), **streaming** and **serialization** (indices are stable,
pointers are not).

The handle's index can be the bindless descriptor index itself — 3.4 and 3.5 fit together.

### 3.6 Asset format versioning

```cpp
struct SdAssetHeader {
    char     magic[4];      // "SDMS", "SDTX", "SDSK"...
    uint32_t version;
    uint64_t sourceHash;    // hash of the source asset
};
```

The loader checks the version: refuse, or migrate. Always keep the source asset alongside the
cooked one — when the version changes, recook.

### 3.7 Skeleton specification

The big one. It gets its own document: `docs/SKELETON.md`.

**Target:** 16 bodies, ~35 actuated DOFs plus a 6-DOF free root.

| Region | Bodies | DOF each |
|---|---|---|
| Pelvis (root) | 1 | 6 (free, not actuated) |
| Spine, chest | 2 | 3 + 3 |
| Neck/head | 1 | 3 |
| Arm (×2) | upper arm, forearm, hand | 3 + 1 + 2 |
| Leg (×2) | thigh, shin, foot | 3 + 1 + 3 |

**Masses** — use Winter's anthropometric fractions, never guess. As a percentage of total body
mass:

| Segment | % |
|---|---|
| Trunk | 49.7 |
| Head | 8.1 |
| Upper arm | 2.8 |
| Forearm | 1.6 |
| Hand | 0.6 |
| Thigh | 10.0 |
| Shank | 4.65 |
| Foot | 1.45 |

(Sums to exactly 100% counting both limbs on each side.)

**Collision:** capsules everywhere **except the feet** — a foot is a box. A capsule rolls, and a
rolling foot cannot stand. That one detail solves half of the balance problems in v0.3.

**Realistic joint limits:** knees do not hyperextend, elbows do not bend backwards, shoulders are
not free balls. An unrealistic limit **will** be exploited by the policy, and the motion comes
out alien.

The document also carries the mapping to the SMPL skeleton used by AMASS, and the **control
rate** (60 Hz) — both are part of the policy contract.

### Deliberately disposable

Shadow technique, GI approach, material system, post stack, scene structure, blendshape count,
hair BSDF, serialization. Write the ugly version, use it, and replace it only when it hurts.

---

## 4. Stack

### Settled

| Area | Choice | Note |
|---|---|---|
| Language | C++20 | |
| Build | CMake + Ninja | CMake is the source of truth — no `.sln` in the repo |
| Editor | CLion (non-commercial licence) | Any editor works via `compile_commands.json` |
| Compiler | MSVC, from Visual Studio Community 2026 | `amd64`. Full VS kept as an emergency debugger |
| Render API | **Vulkan 1.4** | `dynamic_rendering` and `synchronization2` are core |
| Init / memory | vk-bootstrap + **VMA** | Do not write a custom allocator |
| Shaders | HLSL → SPIR-V via DXC | Hot reload from v0.1 |
| Render architecture | Clustered forward + depth prepass, bindless | |
| Character physics | **PhysX 5**, reduced-coordinate articulations | Maximal coordinates jitter under high gain — a hard limit, not a tuning issue |
| World physics | PhysX 5 (or Jolt) | |
| Character control | **Active ragdoll with a trained policy (AMP)** | Not hand-tuned PD — that is where everyone stalls |
| Lighting | Hybrid: offline baked GI + dynamic direct | Baking is the solo developer's superpower: it can cook all night |
| Tonemap | ACES or AgX | Never Reinhard |
| Dev GPU | NVIDIA RTX 5080 | Hardware ray tracing, DLSS, Isaac Lab all available |
| Tools | Dear ImGui, Tracy, RenderDoc, Nsight Graphics | PIX is DirectX-only, not useful here |

### Open

| Decision | Options | Note |
|---|---|---|
| **Training stack** | Isaac Lab (on PhysX 5) / MuJoCo MJX / MJX to prototype, Isaac Lab for the final run | **Sim-to-sim gap**: training on a different solver than the runtime makes the policy exploit quirks that do not transfer |
| Policy inference | Hand-written SIMD MLP / ONNX Runtime | A 2–3 layer MLP is ~200 lines and removes the dependency |
| Character base | Scan / Character Creator 4 + Headshot / own photogrammetry | **Do not model a human by hand.** It is the most expensive asset there is |
| Hallway art | Self / contractor | Decide at v1.0 |

### Libraries

| Library | Purpose |
|---|---|
| vk-bootstrap, volk | Vulkan init and function loading |
| VMA | GPU memory |
| PhysX 5 (BSD-3) | Physics and articulations |
| Dear ImGui | Tools and debug UI |
| Tracy | CPU/GPU profiler |
| meshoptimizer | Mesh optimization, LOD |
| Embree | Offline light-bake path tracer |
| OIDN | Bake denoising |
| ISPC Texture Compressor / Compressonator | BCn compression |
| cgltf / ufbx | Mesh and animation import |
| DXC | HLSL → SPIR-V |

All dependencies are declared by the project, never taken from a machine-wide SDK install.
Reproducibility, and no risk of two copies on the include path.

---

## 5. Versions

Every version is an executable that runs with something to look at. **No deadlines** — the order
is what matters.

The "do not do" field matters as much as the deliverables: per-milestone scope creep is what
kills solo projects.

---

### v0.1 — Window and triangle

**Goal:** Vulkan up, loop running, invariants established.

**Deliverables**
- Window, instance/device/swapchain via vk-bootstrap, VMA
- Validation layers **with sync validation** on, warnings treated as errors
- **Explicit physical device selection** — filter by `DISCRETE_GPU` and vendor ID. This machine
  enumerates four adapters, two of them virtual displays; index 0 is not the RTX 5080
- Depth buffer with reverse-Z, one loaded mesh, flycam
- Line and capsule debug draw
- Shader hot reload
- Skeleton of the three clocks with accumulator and interpolation
- Conventions fixed: meters, up axis, handedness, Vulkan Y-flip
- Resources by handle

**Done when**
- A cube spins, the window resizes without crashing, **zero validation warnings**
- Changing a shader on disk updates the image without a restart

**Do not do:** material system, RHI abstraction, shadows, textures, ECS.

---

### v0.2 — A body that falls

**Goal:** a stable articulated ragdoll. The skeleton is born.

**Deliverables**
- **`docs/SKELETON.md`** — the specification from section 3.7
- A PhysX 5 articulation built from that spec
- Fixed physics tick at 240 Hz with render interpolation
- **Deterministic mode** (CPU, fixed seed) for authoring and debugging
- Ragdoll debug draw

**Done when**
- A ragdoll dropped from 2 m falls and settles plausibly, without jitter and without exploding
- Two runs with the same seed produce identical results

**Do not do:** animation, policy, skinning, anything pretty.

---

### v0.3 — GATE: it stands up

**Goal:** the first trained policy. It balances.

> **This is the only step that decides the project's fate.** A physically simulated humanoid
> standing under your own policy is where the thesis is confirmed or not. You get here with the
> renderer still on a clear screen and nothing but debug capsules. **Prioritize reaching this
> over everything else.**

**Deliverables**
- A training environment using **the same skeleton** as the spec — identical, not similar
- A balance and survival reward
- Exported policy, inferred at 60 Hz in the runtime
- A visualization tool for the running policy (ImGui: observations, actions, torques)

**Done when**
- It stands for 30 s without falling
- It takes a lateral shove and recovers, or falls naturally

**Do not do:** locomotion, style, mocap, AMP. **Balance only.**

**If it fails:** simplify the skeleton (fewer DOFs), or start from DeepMimic-style reference
tracking before moving to AMP. Do not add complexity to fix it — remove it.

---

### v0.4 — It walks

**Goal:** convincing locomotion, driven by mocap.

**Deliverables**
- SMPL → Stardust skeleton retargeting pipeline
- A clean, curated dataset (see section 7)
- AMP with a style discriminator plus a task reward
- Foot IK with foot locking, two-bone and FABRIK
- Skinning (linear blend; dual quaternion if needed)

**Done when**
- It walks, turns, stops, changes speed
- The foot does not slide on the floor
- Someone who knows nothing about the project says the motion looks natural

**Do not do:** sad walk, face, pretty lighting.

---

### v0.5 — Light

**Goal:** the scene is already beautiful in grey-box, with no art assets at all.

**Deliverables**
- Full linear pipeline, RGBA16F, ACES/AgX tonemap, physical exposure (EV, lux)
- PBR with GGX + Smith, split-sum IBL, energy compensation
- Bindless + clustered forward + depth prepass
- Cascaded shadow maps with PCF/PCSS and tuned bias
- TAA, physical bloom, 16x anisotropic filtering
- Mips generated in linear space with a Kaiser filter

**Done when**
- A grey-box hallway with window light looks like a photograph of a hallway
- **No item on the correctness checklist is violated** (section 8)

**Do not do:** baked GI, SSR, volumetrics, real materials.

---

### v0.6 — It reacts

**Goal:** pose authority. The collapse.

**Deliverables**
- **Per-body-region authority curve** — animation ↔ physics, blendable (legs give first, torso
  fights, hands go to the face)
- Stumble, fall and get-up behaviours
- Fall and loss-of-balance data
- Impacts transferring momentum correctly

**Done when**
- A hard shove makes him stumble and fall convincingly, **differently on every run**
- The animation → physics transition has no visible pop

**Do not do:** face, VFX, laser.

---

### v0.7 — The laser · *the demo exists*

**Goal:** the money shot. The thesis proven on screen.

**Deliverables**
- A high-intensity dynamic light parented to the **head bone** — physics drives the light
- Raymarched volumetric beam (not a particle), froxel fog with light scattering
- Emissive eyes with SSS bleed into the socket, pupils reacting to light
- Baked GI for the hallway (Embree + OIDN), summed with the dynamic light
- SSR on the polished floor, GTAO, contact shadows
- Scorch decals, GPU particles (smoke, sparks), heat haze

**Done when**
- 60–90 s of scene runs end to end
- The scorch trail differs between runs
- You show someone and they ask *"is that real physics?"*

**Do not do:** photoreal face, final characters, optimization.

---

### v0.8 — Face

**Goal:** captured facial expression. Pillar 2 arrives.

**Deliverables**
- Scanned or purchased base head
- FACS rig with 50–200 blendshapes plus **combination correctives**
- **ARKit (iPhone) → rig** pipeline: mapping matrix for the 52 shapes plus a corrective pass
- Curve editing tool to polish the capture
- Procedural blinks, saccades and micro-tremor layered on top
- Teeth, gums, tongue and mouth interior

**Done when**
- A captured performance reproduces recognizably on the rig
- The emotion reads **without audio**

**Pipeline note:** capture body and face in the **same take** whenever possible. A face captured
separately never matches — breathing, shoulder tension and expression are one thing.

**Do not do:** photoreal skin shading yet (v0.9).

---

### v0.9 — Skin, eyes, hair

**Goal:** character photorealism. Pillar 3 complete.

**Deliverables**
- SSS: start with pre-integrated (Penner), move to separable (Jimenez)
- **Dual-lobe specular** — what separates skin from plastic
- Multi-scale detail plus **wrinkle maps driven by expression**
- Melanin and hemoglobin variation
- Eyes: corneal refraction, iris parallax, **wet meniscus at the lid**, socket AO, limbal ring,
  sclera with SSS
- Strand-based hair with a Marschner/Chiang BSDF, OIT, shadow-map transmittance
- Eyebrows, eyelashes and **peach fuzz**

**Done when**
- **The uncanny valley checklist is all green** (section 8)
- A 5-second close-up does not look like a video game

**Do not do:** optimize. Quality first.

---

### v1.0 — The demo

Hallway art pass, audio, cinematic camera, cloth, stable performance, polish.

**Done when:** you can show it to anyone with no explanation beforehand.

---

### After v1.0

Other powers, interactivity, other scenes, destruction, streaming, more characters.
The engine stops being a project and becomes a tool.

---

## 6. Risks

| Risk | Severity | Mitigation |
|---|---|---|
| **v0.3 fails** — the policy will not balance | Fatal to the thesis | Simplify the skeleton, fewer DOFs, DeepMimic-style tracking before AMP. **Reduce, do not add** |
| **Sim-to-sim gap** — train on one solver, run on another | High | Train on PhysX 5 (Isaac Lab). With MJX, aggressive domain randomization plus a PhysX fine-tune |
| **Missing mocap** for sad walking and falling | High — it is the demo's emotion | Audit the dataset at v0.4, **not v0.6**. Record with a Rokoko or similar if it is missing |
| **Uncanny valley** in the face | High | Section 8 checklist, short close-ups, lighting in your favour, mandatory asymmetry |
| **Uncanny valley of motion** | Medium | Photorealism raises the cost of pillar 1 retroactively: slightly wrong motion on a realistic character reads as a bug. Invest more in capture quality |
| **Over-engineering** | High — it kills solo projects | Second-use-case rule. No RHI abstraction |
| **Loss of momentum** | High over a multi-year project | Always runnable. Screenshot everything |
| Training GPU cost | Low | Rent cloud GPU if needed; training is hours to days, not weeks |

---

## 7. Data

Naturalness comes from **data**, not code. The controller can only be as natural as the mocap it
imitates.

### Free sources

| Source | Content | Note |
|---|---|---|
| **AMASS** | Unified mocap in SMPL | The field's standard. Retargeting baseline |
| **LAFAN1** (Ubisoft) | High-quality locomotion | |
| **CMU Mocap** | Huge | Variable quality |
| **100STYLE** | Locomotion with style variation | Best candidate for a sad walk |
| Mixamo | Convenient | Less natural |

### The known gap

AMASS, LAFAN1 and CMU are overwhelmingly **neutral locomotion**. The scene depends on a **sad
walk** and on **loss of bodily control**.

- Fall and loss-of-balance mocap is scarce in public datasets
- Audit this at **v0.4**. Finding out at v0.6 is the worst possible moment
- If it is missing: record it. "Walk sad" and "stumble" is an afternoon of capture

### Face

iPhone with ARKit (52 blendshapes, solved on device) for prototyping **and probably for the final
result**. Alternatives if it scales: MediaPipe, Faceware, a head-mounted camera with a custom
solver.

### Storage

Raw datasets are **gigabytes** and never go into git, not even with LFS. Raw data lives outside
the repository; the repository holds the **script that downloads and processes it**, plus the
small cooked result.

---

## 8. Correctness checklists

### Lighting — what makes an engine look amateur

None of these is hard. All of them are easy to get silently wrong.

- [ ] Lighting computed in **linear** space, never gamma
- [ ] ACES or AgX tonemap — never Reinhard, never none
- [ ] sRGB vs linear correct: albedo and emissive **sRGB**; normal, roughness, metallic, AO **linear**
- [ ] Decent anti-aliasing — without it, shimmer on every edge and every specular highlight
- [ ] Tuned shadow bias — no acne, no peter-panning
- [ ] **Bounce light** — fully black shadows kill realism more than anything else
- [ ] Well-authored roughness — not uniformly glossy, not uniformly matte
- [ ] Consistent texel density across objects
- [ ] Contact occlusion (AO + contact shadows)
- [ ] Exposure in real units: lux, nits, EV
- [ ] Mips in linear space, Kaiser filter, normal maps renormalized with roughness adjusted

### Uncanny valley — in order of severity

Six of the eight are **authoring detail**, not engine features.

- [ ] Eyes with saccades, pupil response and a wet lid line
- [ ] Skin with imperfection and asymmetry — too clean is fatal
- [ ] A forehead that moves. A rig that cannot move the upper face conveys no emotion
- [ ] Lips with real contact against the teeth, not sliding
- [ ] SSS in thin regions: ear, nostril, lip, eyelid
- [ ] An asymmetric face
- [ ] Micro-tremor in the animation — too smooth is dead
- [ ] Peach fuzz on the silhouette against backlight

---

## 9. Folder layout

```
stardust/
├─ engine/
│  ├─ core/        # memory, jobs, log, math, handles
│  ├─ rhi/         # Vulkan: device, bindless, barriers, swapchain
│  ├─ render/      # clustered forward, shadows, post
│  ├─ sim/         # fixed tick at 240 Hz
│  │  ├─ physics/  # PhysX 5: world + articulations
│  │  ├─ character/# controller, pose authority, IK
│  │  └─ policy/   # trained policy inference
│  ├─ anim/        # retargeting, motion matching, blending
│  ├─ asset/       # import, BCn, mips
│  └─ bake/        # offline path tracer, lightmaps, probes
├─ shaders/
├─ tools/
├─ training/       # Python: Isaac Lab / MuJoCo, AMP
├─ game/
├─ ROADMAP.md
└─ docs/
   ├─ SKELETON.md  # the articulation spec — born at v0.2
   └─ adr/         # architecture decision records
```

`bake/` is deliberately separate from `render/`: it is an offline tool, it is allowed to be slow,
it uses Embree and OIDN, and it **does not ship in the game binary**.

Create each folder when a version actually needs it. The tree above is the destination, not the
starting point — git does not track empty directories anyway.

### Naming conventions

- Namespace `stardust::`, with `namespace sd = stardust;` as an internal alias
- Targets: `stardust-core`, `stardust-rhi`, `stardust-render`, `stardust-sim`, `stardust-asset`
- Macros: `SD_ASSERT`, `SD_PROFILE_SCOPE`, `SD_VK_CHECK`
- Log tag: `[SD]`
- Own formats: `.sdmesh`, `.sdtex`, `.sdscene`, `.sdlight`, `.sdskel`

### Commit messages

```
Imperative subject, up to ~50 characters

Optional body explaining WHY, not what — the diff already
shows what.
```

`Add Vulkan instance creation`, not `Added` or `Adding`.

---

## 10. References

### Physics-based character control
- **DeepMimic** — Peng et al., 2018
- **AMP: Adversarial Motion Priors** — Peng et al., 2021 *(the basis of the chosen architecture)*
- **ASE: Adversarial Skill Embeddings** — Peng et al., 2022
- **PHC: Perpetual Humanoid Control** — Luo et al., 2023
- Winter, *Biomechanics and Motor Control of Human Movement* — segment mass tables

### Animation
- Simon Clavet, *Motion Matching and The Road to Next-Gen Animation* — GDC 2016
- **Learned Motion Matching** — Holden et al., SIGGRAPH 2020

### Lighting and materials
- Karis, *Real Shading in Unreal Engine 4* — 2013
- Lagarde & de Rousiers, *Moving Frostbite to PBR* — 2014
- Hillaire, *Physically Based and Unified Volumetric Rendering in Frostbite* — 2015
- Olsson et al., *Clustered Deferred and Forward Shading* — 2012
- Jimenez et al., *Practical Realtime Strategies for Accurate Indirect Occlusion* (GTAO) — 2016
- Karis, *High Quality Temporal Supersampling* (TAA) — SIGGRAPH 2014
- Bruneton & Neyret — atmospheric scattering
- Pharr, Jakob & Humphreys, *Physically Based Rendering*

### Photoreal characters
- Penner, *Pre-Integrated Skin Shading* — 2011
- Jimenez, *Separable Subsurface Scattering* — 2015
- Jimenez, *Next Generation Character Rendering* — GDC 2013 *(eyes and skin)*
- Marschner et al., 2003 and Chiang et al., 2016 — hair BSDF
- *Digital Emily* / *Digital Ira* — USC ICT

### Vulkan
- vkguide.dev *(modern — teaches dynamic rendering)*
- Sascha Willems' samples
- VMA documentation

---

## 11. How to use this document

- It is **living**. Revise it when closing each version.
- Every decision taken becomes an **ADR** in `docs/adr/`, with context and consequence. A decision
  that is not written down will be relitigated and redone.
- The **invariants in section 3** are not renegotiated without an explicit ADR stating the cost.
- Each version's "do not do" list is a contract with yourself. Strike an item only by moving it to
  another version, never on impulse.
- The question at each step is not "how much is left". It is **"what do I learn from this and what
  does it unlock"**. v0.3 unlocks more than all the others combined.

# manifold — voxel asset exchange format

*One manifest, many planes.*

**Version 1 (draft)** · extension `.manifold` · packed magic `MNF1` · little-endian · MIME `application/octet-stream`

## What manifold is

A container for a voxel asset: a **manifest** in a restricted Scheme subset (`manifoldscm`) plus **layer images** in [PLANE](https://github.com/fieldeffects/plane) format. Each layer is one slice of the volume along a chosen axis, cropped to its own bounding box; empty slices are simply absent.

Two file forms:

- **Folder form (canonical, for authoring and version control):** a directory `name.manifold/` with `manifest.scm` and referenced `.plane` files.
- **Packed form (built artifact, for distribution):** a single `name.manifold` file = magic + manifest + concatenated PLANE payloads.

What the standard deliberately does **not** define:

- palette contents, materials, display names — free-form manifest data
- compression (PLANE payloads are raw)
- animation semantics beyond `fps`
- magic bytes on layers (framing comes from the PLANE header; only the packed container carries `MNF1`)

See [SPEC.md](SPEC.md) for the full specification.

## Packed header — 12 bytes, little-endian

```
byte:  0      4          12
       +------+----------+------------------ ...
       | magic| manifest | manifest + layer planes ...
       |      |   len    |
       +--4---+----8-----+
```

| offset | size | field          | meaning                                  |
| ------ | ---- | -------------- | ---------------------------------------- |
| 0      | 4    | `magic`        | ASCII `MNF1`                             |
| 4      | 8    | `manifest_len` | uint64 LE — bytes of manifest that follow |

Layer PLANE files follow the manifest in **document order** (depth-first, left-to-right over all `(layer ...)` entries). PLANE files are self-delimiting — size is derivable from their 16-byte header — so no lengths are stored.

## Layers — PLANE v1, 16-byte header

Each layer is a complete [PLANE](https://github.com/fieldeffects/plane) file:

| offset | size | field      | meaning                                             |
| ------ | ---- | ---------- | --------------------------------------------------- |
| 0      | 4    | `width`    | uint32 LE — pixels per row, > 0                    |
| 4      | 4    | `height`   | uint32 LE — rows, > 0                              |
| 8      | 1    | `shift`    | MUST be `5` — 32-bit chunks = one RGBA8 pixel        |
| 9      | 4    | `flags`    | MUST be 0 in v1; readers ignore                      |
| 13     | 3    | `reserved` | zero when writing; ignored when reading              |

- Payload starts at **offset 16**, row-major, `stride = width · 4` bytes per row. File size is exactly `16 + height · stride`.
- Manifest `w`,`h` MUST equal the header `width`,`height`.
- **Occupancy is the alpha byte only:** `A = 0` → empty, `A = 255` → solid, anything else is a validation error.
- `(encoding rgba)`: RGB = voxel color. `(encoding palette)`: R = palette index.

## Manifest (manifoldscm)

One s-expression datum whose head symbol is `manifold`. Full grammar in [SPEC.md](SPEC.md) §4. Key reference:

| Key | Required | Meaning |
|---|---|---|
| `(version n)` | yes, first | format version, currently `1` |
| `(name "s")` | no | display name |
| `(dims x y z)` | yes | volume extents |
| `(axis z\|x\|y)` | no, default `z` | layer axis |
| `(encoding rgba\|palette)` | no, default `rgba` | pixel interpretation |
| `(layers ...)` | yes* | layer list (*omit if `chunk-size` present) |
| `(chunk-size n)` / `(chunks ...)` | no | chunked volumes (SPEC §7) |
| `(anim ...)` | no | animation frames (SPEC §8) |

## Conventions (not part of the standard)

- **Two-suffix naming:** keep the extension constant and put interpretation in the filename body: `layers/000.plane`, `fog_mask.plane`, `voxel_ids.plane`.
- **Tooling:** `manifold-pack`, `manifold-unpack`, `manifold-check`.

## Example

```scheme
; tree.manifold/manifest.scm
(manifold
  (version 1)
  (name "tree")
  (dims 64 64 96)
  (axis z)
  (encoding palette)
  (palette
    (1 (color 92 62 40)  (material (roughness 0.9)))
    (2 (color 44 158 66) (material (roughness 0.6) (emissive 0.05))))
  (layers
    (layer (z 0)  (x 20) (y 20) (w 24) (h 24) (file "layers/000.plane"))
    (layer (z 1)  (x 21) (y 21) (w 22) (h 22) (file "layers/001.plane"))
    (layer (z 47) (x 30) (y 30) (w 4)  (h 4)  (file "layers/047.plane"))))
```

## Reference implementation (C23)

`include/manifold.h` + `src/` implement the `manifoldscm` manifest parser, the packed `.manifold` container reader, the PLANE layer reader and the validation rules of SPEC.md section 10.

```sh
make          # builds build/libmanifold.a and build/manifold-check
make test     # unit tests (tests/test_manifold.c)
build/manifold-check name.manifold    # packed file or name.manifold/ folder; exit 0 ok, 1 issues, 2 error
```

## Design rationale, in one paragraph

Layers are raw PLANE files because PLANE's 16-byte header already frames a 2D array exactly — `shift = 5` makes each 32-bit chunk one RGBA8 pixel, so a layer needs no codec at all, and packed concatenation stays self-delimiting. The manifest stays a restricted s-expression grammar (`manifoldscm`) so assets remain diff- and merge-friendly in version control, with unknown keys ignored for forward compatibility. The packed form exists purely as a distribution artifact: magic + length-prefixed canonical manifest + the same PLANE bytes in document order, so pack → unpack → pack is byte-stable.

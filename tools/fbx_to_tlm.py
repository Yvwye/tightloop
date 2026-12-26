"""Convert a static FBX mesh to TightLoop's compact .tlm format.

Usage:
    blender -b --python tools/fbx_to_tlm.py -- <input.fbx> <output.tlm> [texture.png]

.tlm binary layout (little-endian):
    char[4]  "TLM1"
    uint32   vertex_count
    uint32   index_count
    vertex_count * (float32 pos[3], float32 normal[3], float32 color[3])
    index_count * uint32 triangle indices
"""

import struct
import sys
import bpy


def convert_vec(v):
    # Blender Z-up / Y-forward -> engine Y-up / -Z-forward (OpenGL right-handed)
    return (v.x, v.z, -v.y)


def sample_texture(image, uv):
    w, h = image.size
    if w <= 0 or h <= 0:
        return (0.7, 0.7, 0.7)
    ix = max(0, min(w - 1, int(uv.x * w)))
    iy = max(0, min(h - 1, int(uv.y * h)))
    px = image.pixels
    base = (iy * w + ix) * 4
    # Blender stores image pixels in linear space; encode to sRGB for direct vertex color use.
    return tuple(max(0.0, min(1.0, px[base + k])) ** (1.0 / 2.2) for k in range(3))


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    if len(argv) < 2:
        raise SystemExit("usage: fbx_to_tlm.py <input.fbx> <output.tlm> [texture.png]")
    src, dst = argv[0], argv[1]
    image = None
    if len(argv) >= 3:
        image = bpy.data.images.load(argv[2], check_existing=True)

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    bpy.ops.import_scene.fbx(filepath=src)

    verts = []
    indices = []
    min_v = [1e30, 1e30, 1e30]
    max_v = [-1e30, -1e30, -1e30]

    for obj in bpy.data.objects:
        if obj.type != "MESH":
            continue
        mesh = obj.data
        mesh.calc_loop_triangles()
        mw = obj.matrix_world
        uv_layer = mesh.uv_layers.active
        mat = obj.data.materials[0] if obj.data.materials else None
        fallback = (0.55, 0.55, 0.58)
        if mat and mat.use_nodes:
            for node in mat.node_tree.nodes:
                if node.type == "BSDF_PRINCIPLED":
                    c = node.inputs["Base Color"].default_value
                    fallback = (c[0], c[1], c[2])
                    break

        for tri in mesh.loop_triangles:
            for li in tri.loops:
                vi = mesh.loops[li].vertex_index
                p = convert_vec(mw @ mesh.vertices[vi].co)
                for k in range(3):
                    min_v[k] = min(min_v[k], p[k])
                    max_v[k] = max(max_v[k], p[k])
                n = convert_vec(mw.to_3x3() @ mesh.vertices[vi].normal)
                nl = (n[0] ** 2 + n[1] ** 2 + n[2] ** 2) ** 0.5
                if nl > 1e-6:
                    n = (n[0] / nl, n[1] / nl, n[2] / nl)
                else:
                    n = (0.0, 1.0, 0.0)
                if image and uv_layer:
                    c = sample_texture(image, uv_layer.data[li].uv)
                else:
                    c = fallback
                indices.append(len(verts))
                verts.append((p, n, c))

    with open(dst, "wb") as f:
        f.write(struct.pack("<4sII", b"TLM1", len(verts), len(indices)))
        for p, n, c in verts:
            f.write(struct.pack("<9f", p[0], p[1], p[2], n[0], n[1], n[2], c[0], c[1], c[2]))
        f.write(struct.pack("<%dI" % len(indices), *indices))

    print("TLM_OK verts=%d indices=%d bbox_min=%s bbox_max=%s" % (
        len(verts), len(indices),
        [round(x, 3) for x in min_v], [round(x, 3) for x in max_v]))


if __name__ == "__main__":
    main()

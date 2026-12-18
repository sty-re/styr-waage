"""Blender-Skript fuer fotorealistische Studio-, Nah-, Explosions- und Kuechenbilder der Styr-Waage.

Aufruf (Blender 5.2 ohne Oberflaeche):
    blender -b -P renderings\\szene.py -- --szene studio-dreiviertel --schema graphit --variante blende --bildschirm wiegen.png --aufloesung 2400x1600 --ausgabe renderings\\bilder\\studio-dreiviertel-graphit.png
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import sys
import time

import bmesh
import bpy
from mathutils import Euler, Vector

REPO = pathlib.Path(__file__).resolve().parent.parent
RENDERINGS_DIR = pathlib.Path(__file__).resolve().parent
BUILD_DIR = RENDERINGS_DIR / "build"
ASSETS_DIR = RENDERINGS_DIR / "assets"
FIRMWARE_BILDER = REPO / "firmware" / "bilder"

MM = 0.001

# Teile, die im zusammengebauten Zustand aussen oder durch Fugen/Oeffnungen sichtbar sind
SICHTBAR_AUSSEN = {
    "gehaeuse",
    "boden",
    "front",
    "platte",
    "drehknopf",
    "achsbund",
    "kragen",
    "traeger",
    "klemmrahmen",
    "akkudeckel",
    "kappen",
    "fuesse",
    "dichtband",
    "knickdichtung",
    "display",
    "usb",
    "usb_buchse",
    "platine",
    "rueckplatine",
    "drehgeber",
    "m6_fest",
    "anschlagschraube",
    "alu_fest",
    "fangbolzen",
    "magnete",
}


def srgb_zu_linear(c: float) -> float:
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def rgb_linear(rgb: list[float] | tuple[float, float, float]) -> tuple[float, float, float, float]:
    return (srgb_zu_linear(rgb[0]), srgb_zu_linear(rgb[1]), srgb_zu_linear(rgb[2]), 1.0)


def parse_args() -> argparse.Namespace:
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1 :]
    else:
        argv = []
    ap = argparse.ArgumentParser(description="Rendert eine Szene der Styr-Waage in Blender Cycles.")
    ap.add_argument("--szene", required=True, help="Name der Szene")
    ap.add_argument("--schema", default="graphit", choices=["graphit", "weiss"])
    ap.add_argument("--variante", default="blende")
    ap.add_argument("--bildschirm", default="wiegen.png", help="PNG aus firmware/bilder/ oder Pfad")
    ap.add_argument("--bildschirm2", default="kochen-ziel.png", help="Zweites Display fuer beide-farben")
    ap.add_argument("--aufloesung", default="2400x1600", help="BreitexHoehe, z.B. 2400x1600")
    ap.add_argument("--samples", type=int, default=192)
    ap.add_argument("--ausgabe", required=True, help="Ziel-PNG")
    return ap.parse_args(argv)


def loese_bildschirm_pfad(name_oder_pfad: str) -> pathlib.Path:
    p = pathlib.Path(name_oder_pfad)
    if p.is_file():
        return p.resolve()
    p2 = FIRMWARE_BILDER / name_oder_pfad
    if p2.is_file():
        return p2.resolve()
    raise FileNotFoundError(f"Bildschirmseite nicht gefunden: {name_oder_pfad}")


def szene_leeren() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)


def konfiguriere_cycles(breite: int, hoehe: int, samples: int, exposure: float = 0.0) -> None:
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.012
    scene.cycles.use_denoising = True
    scene.cycles.denoiser = "OPENIMAGEDENOISE"
    scene.cycles.denoising_input_passes = "RGB_ALBEDO_NORMAL"
    scene.cycles.max_bounces = 8
    scene.cycles.diffuse_bounces = 4
    scene.cycles.glossy_bounces = 4
    scene.cycles.transmission_bounces = 6
    scene.cycles.transparent_max_bounces = 6
    scene.cycles.sample_clamp_indirect = 8.0
    scene.cycles.pixel_filter_type = "BLACKMAN_HARRIS"
    scene.cycles.filter_width = 1.25

    prefs = bpy.context.preferences.addons["cycles"].preferences
    device_aktiv = False
    for dev_type in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = dev_type
            prefs.get_devices()
            gpus = [d for d in prefs.devices if d.type == dev_type]
            if gpus:
                for d in prefs.devices:
                    d.use = d.type == dev_type
                scene.cycles.device = "GPU"
                device_aktiv = True
                break
        except Exception:  # noqa: BLE001
            continue
    if not device_aktiv:
        scene.cycles.device = "CPU"

    scene.render.resolution_x = breite
    scene.render.resolution_y = hoehe
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.image_settings.color_depth = "8"
    scene.render.image_settings.compression = 15

    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:  # noqa: BLE001
        scene.view_settings.look = "None"
    scene.view_settings.exposure = exposure
    scene.view_settings.gamma = 1.0


def konfiguriere_objektiv_optik(verzeichnung: float = -0.0025, dispersion: float = 0.0012) -> None:
    """Subtile physikalische Objektiv-Optik im Blender 5.2 Compositor (kein Gluehen)."""
    scene = bpy.context.scene
    ng = bpy.data.node_groups.new("ObjektivOptik", "CompositorNodeTree")
    ng.interface.new_socket("Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    scene.compositing_node_group = ng

    rl = ng.nodes.new("CompositorNodeRLayers")
    rl.location = (-300, 0)
    ld = ng.nodes.new("CompositorNodeLensdist")
    ld.location = (0, 0)
    ld.inputs["Distortion"].default_value = verzeichnung
    ld.inputs["Dispersion"].default_value = dispersion
    ld.inputs["Fit"].default_value = True
    out = ng.nodes.new("NodeGroupOutput")
    out.location = (300, 0)

    ng.links.new(rl.outputs["Image"], ld.inputs["Image"])
    ng.links.new(ld.outputs["Image"], out.inputs["Image"])


# ---------------------------------------------------------------------------
# Mesh-Import aus export.py (OBJ in mm -> m, saubere CAD-Normalen)
# ---------------------------------------------------------------------------

def lade_obj_mesh(pfad: pathlib.Path, name: str, sharp_angle_deg: float = 32.0) -> bpy.types.Mesh:
    verts = []
    faces = []
    with pfad.open("r", encoding="utf-8") as f:
        for zeile in f:
            if zeile.startswith("v "):
                _, x, y, z = zeile.split()
                verts.append((float(x) * MM, float(y) * MM, float(z) * MM))
            elif zeile.startswith("f "):
                teile = zeile.split()[1:]
                faces.append(tuple(int(t.split("/")[0]) - 1 for t in teile))

    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)

    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    grenze = math.radians(sharp_angle_deg)
    for face in bm.faces:
        face.smooth = True
    for edge in bm.edges:
        if len(edge.link_faces) == 2:
            edge.smooth = edge.calc_face_angle(0.0) < grenze
        else:
            edge.smooth = False
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    return mesh


# ---------------------------------------------------------------------------
# Materialien (kalibriert auf Jet Black #161618, Anthracite #3a3a3e, RAL 9003)
# ---------------------------------------------------------------------------

def _neues_material(name: str):
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.location = (600, 0)
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.location = (260, 0)
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat, nt, bsdf, out


def mat_petg(
    name: str,
    srgb: list[float],
    druck_achse: list[float] | None,
    schicht_staerke: float = 0.34,
    rauheit: float = 0.50,
    bevel_mm: float = 0.18,
) -> bpy.types.Material:
    """Mattes 3D-gedrucktes PETG:
    - Feine matte Koernung vom strukturierten Druckblech auf Bett-Flaechen (dot(N, druck_achse) < -0.95):
      in der Totale als ruhiges mattes Finish, in der Nahaufnahme klar erkennbar.
    - Feine 45-Grad-Bahnen auf Top-Layer-Flaechen (dot(N, druck_achse) > 0.95).
    - Feine, glaubwuerdige 0,18-mm-Schichtlinien an Seitenwaenden und 45-Grad-Fasen.
    """
    mat, nt, bsdf, _ = _neues_material(name)
    col = rgb_linear(srgb)
    helligkeit = (srgb[0] + srgb[1] + srgb[2]) / 3.0
    bsdf.inputs["Base Color"].default_value = col
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["IOR"].default_value = 1.49
    # Gedaempfter Glanz fuer echtes mattes PETG, damit Jet Black (#161618) und Anthrazit (#3a3a3e) satt bleiben
    bsdf.inputs["Specular IOR Level"].default_value = 0.20 if helligkeit < 0.15 else (0.26 if helligkeit < 0.5 else 0.38)
    bsdf.inputs["Coat Weight"].default_value = 0.008
    bsdf.inputs["Coat Roughness"].default_value = 0.42

    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = bevel_mm * MM
    bevel.location = (-360, -260)

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    texcoord.location = (-1500, 0)

    # Feine, matte PEI-Struktur (~0,18 mm feines Korn, kein grobes Schleifpapier!)
    noise_warp = nt.nodes.new("ShaderNodeTexNoise")
    noise_warp.inputs["Scale"].default_value = 3200.0
    noise_warp.inputs["Detail"].default_value = 3.0
    noise_warp.inputs["Roughness"].default_value = 0.55
    noise_warp.location = (-1260, 140)
    nt.links.new(texcoord.outputs["Object"], noise_warp.inputs["Vector"])

    warp_scale = nt.nodes.new("ShaderNodeVectorMath")
    warp_scale.operation = "SCALE"
    warp_scale.inputs["Scale"].default_value = 0.00014
    warp_scale.location = (-1040, 140)
    nt.links.new(noise_warp.outputs["Color"], warp_scale.inputs[0])

    warp_add = nt.nodes.new("ShaderNodeVectorMath")
    warp_add.operation = "ADD"
    warp_add.location = (-860, 100)
    nt.links.new(texcoord.outputs["Object"], warp_add.inputs[0])
    nt.links.new(warp_scale.outputs["Vector"], warp_add.inputs[1])

    vor_pei = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_pei.feature = "SMOOTH_F1"
    vor_pei.inputs["Scale"].default_value = 5400.0
    vor_pei.inputs["Smoothness"].default_value = 0.30
    vor_pei.inputs["Randomness"].default_value = 0.92
    vor_pei.location = (-660, 160)
    nt.links.new(warp_add.outputs["Vector"], vor_pei.inputs["Vector"])

    noise_fine = nt.nodes.new("ShaderNodeTexNoise")
    noise_fine.inputs["Scale"].default_value = 11500.0
    noise_fine.inputs["Detail"].default_value = 4.0
    noise_fine.location = (-660, -40)
    nt.links.new(warp_add.outputs["Vector"], noise_fine.inputs["Vector"])

    mix_pei = nt.nodes.new("ShaderNodeMath")
    mix_pei.operation = "MULTIPLY_ADD"
    mix_pei.inputs[1].default_value = 0.30
    mix_pei.location = (-440, 80)
    nt.links.new(noise_fine.outputs["Fac"], mix_pei.inputs[0])
    nt.links.new(vor_pei.outputs["Distance"], mix_pei.inputs[2])

    noise_r = nt.nodes.new("ShaderNodeTexNoise")
    noise_r.inputs["Scale"].default_value = 1800.0
    noise_r.inputs["Detail"].default_value = 4.0
    noise_r.inputs["Roughness"].default_value = 0.55
    noise_r.location = (-860, 340)
    nt.links.new(texcoord.outputs["Object"], noise_r.inputs["Vector"])

    if druck_achse is not None:
        # 1. Hoehe h entlang der realen Druckachse (feine 0,18-mm-Schichten)
        dot_pos = nt.nodes.new("ShaderNodeVectorMath")
        dot_pos.operation = "DOT_PRODUCT"
        dot_pos.inputs[1].default_value = tuple(druck_achse)
        dot_pos.location = (-1160, -240)
        nt.links.new(texcoord.outputs["Object"], dot_pos.inputs[0])

        mul_freq = nt.nodes.new("ShaderNodeMath")
        mul_freq.operation = "MULTIPLY"
        mul_freq.inputs[1].default_value = math.pi / 0.00018
        mul_freq.location = (-960, -240)
        nt.links.new(dot_pos.outputs["Value"], mul_freq.inputs[0])

        sin_node = nt.nodes.new("ShaderNodeMath")
        sin_node.operation = "SINE"
        sin_node.location = (-780, -240)
        nt.links.new(mul_freq.outputs["Value"], sin_node.inputs[0])

        abs_sin = nt.nodes.new("ShaderNodeMath")
        abs_sin.operation = "ABSOLUTE"
        abs_sin.location = (-600, -240)
        nt.links.new(sin_node.outputs["Value"], abs_sin.inputs[0])

        pow_bead = nt.nodes.new("ShaderNodeMath")
        pow_bead.operation = "POWER"
        pow_bead.inputs[1].default_value = 0.58
        pow_bead.location = (-440, -240)
        nt.links.new(abs_sin.outputs["Value"], pow_bead.inputs[0])

        # Dezente 1D-Z-Varianz zwischen Schichten
        noise_z = nt.nodes.new("ShaderNodeTexNoise")
        noise_z.noise_dimensions = "1D"
        noise_z.inputs["Scale"].default_value = 2100.0
        noise_z.inputs["Detail"].default_value = 2.0
        noise_z.location = (-960, -420)
        nt.links.new(dot_pos.outputs["Value"], noise_z.inputs["W"])

        mod_z = nt.nodes.new("ShaderNodeMapRange")
        mod_z.inputs["From Min"].default_value = 0.25
        mod_z.inputs["From Max"].default_value = 0.75
        mod_z.inputs["To Min"].default_value = 0.78
        mod_z.inputs["To Max"].default_value = 1.18
        mod_z.location = (-660, -420)
        nt.links.new(noise_z.outputs["Fac"], mod_z.inputs["Value"])

        noise_z_slow = nt.nodes.new("ShaderNodeTexNoise")
        noise_z_slow.noise_dimensions = "1D"
        noise_z_slow.inputs["Scale"].default_value = 280.0
        noise_z_slow.inputs["Detail"].default_value = 2.0
        noise_z_slow.location = (-960, -580)
        nt.links.new(dot_pos.outputs["Value"], noise_z_slow.inputs["W"])

        # 2. Orientierungsmasken (Seitenwand/Fase, Bett-Seite, Top-Layer-Seite)
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        geom.location = (-1380, -720)
        vec_trans = nt.nodes.new("ShaderNodeVectorTransform")
        vec_trans.vector_type = "NORMAL"
        vec_trans.convert_from = "WORLD"
        vec_trans.convert_to = "OBJECT"
        vec_trans.location = (-1160, -720)
        nt.links.new(geom.outputs["Normal"], vec_trans.inputs["Vector"])

        dot_n = nt.nodes.new("ShaderNodeVectorMath")
        dot_n.operation = "DOT_PRODUCT"
        dot_n.inputs[1].default_value = tuple(druck_achse)
        dot_n.location = (-960, -720)
        nt.links.new(vec_trans.outputs["Vector"], dot_n.inputs[0])

        abs_n = nt.nodes.new("ShaderNodeMath")
        abs_n.operation = "ABSOLUTE"
        abs_n.location = (-780, -720)
        nt.links.new(dot_n.outputs["Value"], abs_n.inputs[0])

        mask_seite = nt.nodes.new("ShaderNodeMapRange")
        mask_seite.clamp = True
        mask_seite.inputs["From Min"].default_value = 0.85
        mask_seite.inputs["From Max"].default_value = 0.97
        mask_seite.inputs["To Min"].default_value = 1.0
        mask_seite.inputs["To Max"].default_value = 0.0
        mask_seite.location = (-580, -720)
        nt.links.new(abs_n.outputs["Value"], mask_seite.inputs["Value"])

        # Bettflaeche: dot_n nahe -1.0 -> feine matte PEI-Koernung
        mask_pei = nt.nodes.new("ShaderNodeMapRange")
        mask_pei.clamp = True
        mask_pei.inputs["From Min"].default_value = -0.96
        mask_pei.inputs["From Max"].default_value = -0.84
        mask_pei.inputs["To Min"].default_value = 1.0
        mask_pei.inputs["To Max"].default_value = 0.0
        mask_pei.location = (-580, -900)
        nt.links.new(dot_n.outputs["Value"], mask_pei.inputs["Value"])

        # Oberseite (Top-Layer beim Druck): dot_n nahe +1.0 -> feine 45-Grad-Bahnen
        mask_top = nt.nodes.new("ShaderNodeMapRange")
        mask_top.clamp = True
        mask_top.inputs["From Min"].default_value = 0.84
        mask_top.inputs["From Max"].default_value = 0.96
        mask_top.inputs["To Min"].default_value = 0.0
        mask_top.inputs["To Max"].default_value = 1.0
        mask_top.location = (-580, -1080)
        nt.links.new(dot_n.outputs["Value"], mask_top.inputs["Value"])

        # 45-Grad-Bahnen (0,42 mm Linienbreite) fuer Top-Layer
        sep_xyz = nt.nodes.new("ShaderNodeSeparateXYZ")
        sep_xyz.location = (-1160, 260)
        nt.links.new(texcoord.outputs["Object"], sep_xyz.inputs["Vector"])
        diag_add = nt.nodes.new("ShaderNodeMath")
        diag_add.operation = "ADD"
        diag_add.location = (-960, 260)
        nt.links.new(sep_xyz.outputs["X"], diag_add.inputs[0])
        nt.links.new(sep_xyz.outputs["Y"], diag_add.inputs[1])
        mul_bahn = nt.nodes.new("ShaderNodeMath")
        mul_bahn.operation = "MULTIPLY"
        mul_bahn.inputs[1].default_value = math.pi / (0.00042 * math.sqrt(2.0))
        mul_bahn.location = (-780, 260)
        nt.links.new(diag_add.outputs["Value"], mul_bahn.inputs[0])
        sin_bahn = nt.nodes.new("ShaderNodeMath")
        sin_bahn.operation = "SINE"
        sin_bahn.location = (-600, 260)
        nt.links.new(mul_bahn.outputs["Value"], sin_bahn.inputs[0])
        abs_bahn = nt.nodes.new("ShaderNodeMath")
        abs_bahn.operation = "ABSOLUTE"
        abs_bahn.location = (-440, 260)
        nt.links.new(sin_bahn.outputs["Value"], abs_bahn.inputs[0])

        # Schicht-Hoehenfeld
        mul_s1 = nt.nodes.new("ShaderNodeMath")
        mul_s1.operation = "MULTIPLY"
        mul_s1.location = (-260, -240)
        nt.links.new(pow_bead.outputs["Value"], mul_s1.inputs[0])
        nt.links.new(mod_z.outputs["Result"], mul_s1.inputs[1])

        mul_s2 = nt.nodes.new("ShaderNodeMath")
        mul_s2.operation = "MULTIPLY"
        mul_s2.location = (-100, -240)
        nt.links.new(mul_s1.outputs["Value"], mul_s2.inputs[0])
        nt.links.new(mask_seite.outputs["Result"], mul_s2.inputs[1])

        # Rauheit Seitenwand
        inv_bead = nt.nodes.new("ShaderNodeMapRange")
        inv_bead.clamp = True
        inv_bead.inputs["From Min"].default_value = 0.0
        inv_bead.inputs["From Max"].default_value = 1.0
        inv_bead.inputs["To Min"].default_value = min(0.70, rauheit + 0.06)
        inv_bead.inputs["To Max"].default_value = max(0.36, rauheit - 0.05)
        inv_bead.location = (-260, 320)
        nt.links.new(pow_bead.outputs["Value"], inv_bead.inputs["Value"])

        z_rough_shift = nt.nodes.new("ShaderNodeMapRange")
        z_rough_shift.inputs["From Min"].default_value = 0.25
        z_rough_shift.inputs["From Max"].default_value = 0.75
        z_rough_shift.inputs["To Min"].default_value = -0.025
        z_rough_shift.inputs["To Max"].default_value = 0.025
        z_rough_shift.location = (-260, 480)
        nt.links.new(noise_z_slow.outputs["Fac"], z_rough_shift.inputs["Value"])

        rough_seite = nt.nodes.new("ShaderNodeMath")
        rough_seite.operation = "ADD"
        rough_seite.use_clamp = True
        rough_seite.location = (-60, 360)
        nt.links.new(inv_bead.outputs["Result"], rough_seite.inputs[0])
        nt.links.new(z_rough_shift.outputs["Result"], rough_seite.inputs[1])

        # Rauheit Bettflaeche (matt-seidig, ruhig, kein Glitzersand!)
        rough_pei = nt.nodes.new("ShaderNodeMapRange")
        rough_pei.clamp = True
        rough_pei.inputs["From Min"].default_value = 0.15
        rough_pei.inputs["From Max"].default_value = 0.85
        rough_pei.inputs["To Min"].default_value = max(0.38, rauheit - 0.05)
        rough_pei.inputs["To Max"].default_value = min(0.66, rauheit + 0.06)
        rough_pei.location = (-260, 120)
        nt.links.new(mix_pei.outputs["Value"], rough_pei.inputs["Value"])

        mix_rough = nt.nodes.new("ShaderNodeMix")
        mix_rough.data_type = "FLOAT"
        mix_rough.location = (110, 220)
        nt.links.new(mask_pei.outputs["Result"], mix_rough.inputs["Factor"])
        nt.links.new(rough_seite.outputs["Value"], mix_rough.inputs["A"])
        nt.links.new(rough_pei.outputs["Result"], mix_rough.inputs["B"])
        nt.links.new(mix_rough.outputs["Result"], bsdf.inputs["Roughness"])

        # Bump 1: feine Schichtlinien an Seitenwaenden & Fasen
        bump_layer = nt.nodes.new("ShaderNodeBump")
        bump_layer.inputs["Strength"].default_value = schicht_staerke
        bump_layer.inputs["Distance"].default_value = 0.000020
        bump_layer.location = (20, -240)
        nt.links.new(mul_s2.outputs["Value"], bump_layer.inputs["Height"])
        nt.links.new(bevel.outputs["Normal"], bump_layer.inputs["Normal"])

        # Bump 2: feine matte PEI-Koernung auf Bett-Flaechen + feine Bahnen auf Top-Layern
        mul_pei_m = nt.nodes.new("ShaderNodeMath")
        mul_pei_m.operation = "MULTIPLY"
        mul_pei_m.location = (-220, 40)
        nt.links.new(mix_pei.outputs["Value"], mul_pei_m.inputs[0])
        nt.links.new(mask_pei.outputs["Result"], mul_pei_m.inputs[1])

        mul_top_m = nt.nodes.new("ShaderNodeMath")
        mul_top_m.operation = "MULTIPLY"
        mul_top_m.location = (-220, -100)
        nt.links.new(abs_bahn.outputs["Value"], mul_top_m.inputs[0])
        nt.links.new(mask_top.outputs["Result"], mul_top_m.inputs[1])

        add_flaeche = nt.nodes.new("ShaderNodeMath")
        add_flaeche.operation = "MULTIPLY_ADD"
        add_flaeche.inputs[1].default_value = 0.55
        add_flaeche.location = (-40, 20)
        nt.links.new(mul_top_m.outputs["Value"], add_flaeche.inputs[0])
        nt.links.new(mul_pei_m.outputs["Value"], add_flaeche.inputs[2])

        bump_pei = nt.nodes.new("ShaderNodeBump")
        bump_pei.inputs["Strength"].default_value = 0.24
        bump_pei.inputs["Distance"].default_value = 0.000022
        bump_pei.location = (170, -240)
        nt.links.new(add_flaeche.outputs["Value"], bump_pei.inputs["Height"])
        nt.links.new(bump_layer.outputs["Normal"], bump_pei.inputs["Normal"])
        nt.links.new(bump_pei.outputs["Normal"], bsdf.inputs["Normal"])
    else:
        map_r = nt.nodes.new("ShaderNodeMapRange")
        map_r.inputs["From Min"].default_value = 0.25
        map_r.inputs["From Max"].default_value = 0.75
        map_r.inputs["To Min"].default_value = max(0.36, rauheit - 0.04)
        map_r.inputs["To Max"].default_value = min(0.68, rauheit + 0.05)
        nt.links.new(noise_r.outputs["Fac"], map_r.inputs["Value"])
        nt.links.new(map_r.outputs["Result"], bsdf.inputs["Roughness"])
        nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def mat_display_koerper(name: str = "mat_display_koerper") -> bpy.types.Material:
    mat, _, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = (0.003, 0.003, 0.0035, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.22
    bsdf.inputs["Specular IOR Level"].default_value = 0.45
    return mat


def mat_display_deckglas(
    bild_pfad: pathlib.Path,
    u_min: float,
    u_max: float,
    v_min: float,
    v_max: float,
    emission_staerke: float = 1.25,
    name: str = "mat_display_deckglas",
) -> bpy.types.Material:
    """Durchgehende 105,5 x 67,2 mm Deckglasscheibe:
    - Aussen: tiefschwarzer Glasrand (Black Silk)
    - Innen (aktive 95,04 x 53,86 mm Flaeche): helles, klares IPS-Panel mit echter Firmware-PNG
    - Darueber eine einheitliche spiegelnde Glas-Oberflaeche (IOR 1.52) fuer feine Reflexion.
    """
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = (0.0022, 0.0022, 0.0026, 1.0)
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Roughness"].default_value = 0.015
    bsdf.inputs["IOR"].default_value = 1.52
    bsdf.inputs["Specular IOR Level"].default_value = 0.56
    bsdf.inputs["Coat Weight"].default_value = 1.0
    bsdf.inputs["Coat Roughness"].default_value = 0.012
    bsdf.inputs["Coat IOR"].default_value = 1.52

    tc = nt.nodes.new("ShaderNodeTexCoord")
    tc.location = (-1100, 120)
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    sep.location = (-900, 120)
    nt.links.new(tc.outputs["UV"], sep.inputs["Vector"])

    # UV von [u_min..u_max, v_min..v_max] auf [0..1, 0..1] fuer die aktive Flaeche mappen
    map_u = nt.nodes.new("ShaderNodeMapRange")
    map_u.clamp = False
    map_u.inputs["From Min"].default_value = u_min
    map_u.inputs["From Max"].default_value = u_max
    map_u.inputs["To Min"].default_value = 0.0
    map_u.inputs["To Max"].default_value = 1.0
    map_u.location = (-700, 240)
    nt.links.new(sep.outputs["X"], map_u.inputs["Value"])

    map_v = nt.nodes.new("ShaderNodeMapRange")
    map_v.clamp = False
    map_v.inputs["From Min"].default_value = v_min
    map_v.inputs["From Max"].default_value = v_max
    map_v.inputs["To Min"].default_value = 0.0
    map_v.inputs["To Max"].default_value = 1.0
    map_v.location = (-700, 20)
    nt.links.new(sep.outputs["Y"], map_v.inputs["Value"])

    comb = nt.nodes.new("ShaderNodeCombineXYZ")
    comb.location = (-500, 140)
    nt.links.new(map_u.outputs["Result"], comb.inputs["X"])
    nt.links.new(map_v.outputs["Result"], comb.inputs["Y"])

    # Rechteck-Maske fuer aktive Flaeche (damit IPS-Schwarzwert-Sockel nur im aktiven Bereich liegt!)
    ge_u = nt.nodes.new("ShaderNodeMath")
    ge_u.operation = "GREATER_THAN"
    ge_u.inputs[1].default_value = 0.0
    nt.links.new(map_u.outputs["Result"], ge_u.inputs[0])
    le_u = nt.nodes.new("ShaderNodeMath")
    le_u.operation = "LESS_THAN"
    le_u.inputs[1].default_value = 1.0
    nt.links.new(map_u.outputs["Result"], le_u.inputs[0])
    in_u = nt.nodes.new("ShaderNodeMath")
    in_u.operation = "MULTIPLY"
    nt.links.new(ge_u.outputs["Value"], in_u.inputs[0])
    nt.links.new(le_u.outputs["Value"], in_u.inputs[1])

    ge_v = nt.nodes.new("ShaderNodeMath")
    ge_v.operation = "GREATER_THAN"
    ge_v.inputs[1].default_value = 0.0
    nt.links.new(map_v.outputs["Result"], ge_v.inputs[0])
    le_v = nt.nodes.new("ShaderNodeMath")
    le_v.operation = "LESS_THAN"
    le_v.inputs[1].default_value = 1.0
    nt.links.new(map_v.outputs["Result"], le_v.inputs[0])
    in_v = nt.nodes.new("ShaderNodeMath")
    in_v.operation = "MULTIPLY"
    nt.links.new(ge_v.outputs["Value"], in_v.inputs[0])
    nt.links.new(le_v.outputs["Value"], in_v.inputs[1])

    in_aktiv = nt.nodes.new("ShaderNodeMath")
    in_aktiv.operation = "MULTIPLY"
    nt.links.new(in_u.outputs["Value"], in_aktiv.inputs[0])
    nt.links.new(in_v.outputs["Value"], in_aktiv.inputs[1])

    img = bpy.data.images.load(str(bild_pfad), check_existing=True)
    img.colorspace_settings.name = "sRGB"

    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.extension = "CLIP"
    tex.interpolation = "Cubic"
    tex.location = (-320, 140)
    nt.links.new(comb.outputs["Vector"], tex.inputs["Vector"])

    # Dezenter IPS-Schwarzwert-Sockel nur innerhalb der aktiven Flaeche (Black-Silk-Rand bleibt tiefschwarz!)
    add_ips = nt.nodes.new("ShaderNodeMix")
    add_ips.data_type = "RGBA"
    add_ips.blend_type = "ADD"
    add_ips.inputs["B"].default_value = (0.0022, 0.0025, 0.0030, 1.0)
    add_ips.location = (-40, 140)
    nt.links.new(in_aktiv.outputs["Value"], add_ips.inputs["Factor"])
    nt.links.new(tex.outputs["Color"], add_ips.inputs["A"])

    # Emission ausserhalb der aktiven Flaeche strikt 0
    mask_em = nt.nodes.new("ShaderNodeMix")
    mask_em.data_type = "RGBA"
    mask_em.inputs["A"].default_value = (0.0, 0.0, 0.0, 1.0)
    mask_em.location = (110, 140)
    nt.links.new(in_aktiv.outputs["Value"], mask_em.inputs["Factor"])
    nt.links.new(add_ips.outputs["Result"], mask_em.inputs["B"])

    nt.links.new(mask_em.outputs["Result"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = emission_staerke
    return mat


def mat_metall(
    name: str,
    srgb: list[float],
    rauheit: float = 0.25,
    bevel_mm: float = 0.18,
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Metallic"].default_value = 0.96
    bsdf.inputs["Roughness"].default_value = rauheit

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 600.0
    noise.inputs["Detail"].default_value = 5.0
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])

    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = max(0.10, rauheit - 0.05)
    mr.inputs["To Max"].default_value = min(0.55, rauheit + 0.06)
    nt.links.new(noise.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])

    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = bevel_mm * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_gummi(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = 0.62
    bsdf.inputs["Specular IOR Level"].default_value = 0.28
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.30 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_platine(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = 0.28
    bsdf.inputs["Coat Weight"].default_value = 0.35
    bsdf.inputs["Coat Roughness"].default_value = 0.16
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.14 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_akku(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Metallic"].default_value = 0.72
    bsdf.inputs["Roughness"].default_value = 0.32
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.30 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_kabel(name: str, teil_name: str = "") -> bpy.types.Material:
    mat, _, bsdf, _ = _neues_material(name)
    if teil_name == "displaykabel":
        bsdf.inputs["Base Color"].default_value = rgb_linear((0.56, 0.28, 0.055))
        bsdf.inputs["Metallic"].default_value = 0.28
        bsdf.inputs["Roughness"].default_value = 0.24
        bsdf.inputs["Coat Weight"].default_value = 0.40
    else:
        bsdf.inputs["Base Color"].default_value = rgb_linear((0.06, 0.06, 0.065))
        bsdf.inputs["Metallic"].default_value = 0.0
        bsdf.inputs["Roughness"].default_value = 0.56
        bsdf.inputs["Specular IOR Level"].default_value = 0.25
    return mat


def material_fuer_teil(
    teil_name: str,
    info: dict,
    schema: str,
    prefix: str,
) -> bpy.types.Material:
    rolle = info["rolle"]
    srgb = list(info["farben"][schema])
    mat_name = f"{prefix}_{teil_name}_{schema}"

    # Exakte Ziel-Farbgebung aus gehaeuse/README.md und farbe(...)
    # Front/Knopf Jet Black (#161618), Graphit Anthracite (#3a3a3e), Weiss Signalweiss RAL 9003 (#ececef)
    if info["gruppe"] == "druck":
        if rolle in ("front", "knopf") and srgb[0] < 0.15:
            # #161618 Zielwert nach AgX (leichte Kompensation fuer AgX-Schattenkurve -> landet exakt bei ~#161618)
            return mat_petg(mat_name, [0.105, 0.105, 0.114], info["druck_achse"], schicht_staerke=0.34, rauheit=0.56, bevel_mm=0.16)
        if schema == "weiss" and rolle in ("koerper", "platte"):
            # RAL 9003 Signalweiss
            return mat_petg(mat_name, [0.92, 0.925, 0.935], info["druck_achse"], schicht_staerke=0.30, rauheit=0.46, bevel_mm=0.18)
        if schema == "graphit" and rolle in ("koerper", "platte"):
            # #3a3a3e = (0.227, 0.227, 0.243) sRGB
            return mat_petg(mat_name, [0.227, 0.227, 0.243], info["druck_achse"], schicht_staerke=0.34, rauheit=0.54, bevel_mm=0.18)
        return mat_petg(mat_name, srgb, info["druck_achse"], schicht_staerke=0.32, rauheit=0.55, bevel_mm=0.18)

    if teil_name == "display":
        return mat_display_koerper(mat_name)
    if rolle == "gummi":
        return mat_gummi(mat_name, srgb)
    if rolle == "alu":
        return mat_metall(mat_name, srgb, rauheit=0.28, bevel_mm=0.20)
    if rolle == "stahl":
        return mat_metall(mat_name, srgb, rauheit=0.22, bevel_mm=0.15)
    if rolle == "platine":
        return mat_platine(mat_name, srgb)
    if rolle == "akku":
        return mat_akku(mat_name, srgb)
    if rolle == "kabel":
        return mat_kabel(mat_name, teil_name=teil_name)
    return mat_petg(mat_name, srgb, None, schicht_staerke=0.0, rauheit=0.48, bevel_mm=0.12)


# ---------------------------------------------------------------------------
# Waage laden (inkl. buendigem 105,5 x 67,2 mm Deckglas)
# ---------------------------------------------------------------------------

def erstelle_display_deckglas_objekt(
    meta: dict,
    bild_pfad: pathlib.Path,
    emission_staerke: float,
    name: str,
) -> bpy.types.Object:
    d = meta["display"]
    norm = Vector(d["normale_aussen"]).normalized()
    # Exakt buendig bei n_glas (0.005 mm vor dem leicht zurueckgesetzten Display-Kern -> kein Z-Fighting)
    ecken = [Vector(p) * MM + norm * (0.005 * MM) for p in d["glas_ecken"]]

    du0, du1, dv0, dv1 = d["glas_uv_mm"]
    au0, au1, av0, av1 = d["aktiv_uv_mm"]
    u_min = (au0 - du0) / (du1 - du0)
    u_max = (au1 - du0) / (du1 - du0)
    # v in masse.toml laeuft von oben (kleines v) nach unten (grosses v); UV-Y laeuft von unten (0) nach oben (1)
    v_min = (dv1 - av1) / (dv1 - dv0)
    v_max = (dv1 - av0) / (dv1 - dv0)

    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(v) for v in ecken], [], [(0, 1, 2, 3)])
    uv_layer = mesh.uv_layers.new(name="UVMap")
    for loop_idx, uv in enumerate([(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]):
        uv_layer.data[loop_idx].uv = uv
    mesh.update()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(
        mat_display_deckglas(bild_pfad, u_min, u_max, v_min, v_max, emission_staerke, name=f"mat_{name}")
    )
    return obj


def lade_waage(
    variante: str,
    schema: str,
    bildschirm_pfad: pathlib.Path,
    alle_teile: bool = False,
    emission_staerke: float = 1.25,
    prefix: str = "waage",
) -> tuple[bpy.types.Object, dict[str, bpy.types.Object], dict]:
    ordner = BUILD_DIR / variante
    meta_pfad = ordner / "teile.json"
    if not meta_pfad.is_file():
        raise FileNotFoundError(f"teile.json fehlt: {meta_pfad}. Erst renderings/export.py ausfuehren.")
    meta = json.loads(meta_pfad.read_text(encoding="utf-8"))

    root = bpy.data.objects.new(prefix, None)
    bpy.context.collection.objects.link(root)

    objekte: dict[str, bpy.types.Object] = {}
    norm_front = Vector(meta["display"]["normale_aussen"]).normalized()

    for teil_name, info in meta["teile"].items():
        if info["rolle"] == "raum":
            continue
        if not alle_teile and teil_name not in SICHTBAR_AUSSEN:
            continue
        winkel = 70.0 if teil_name.startswith("kabel_") else 32.0
        mesh = lade_obj_mesh(ordner / info["datei"], f"{prefix}_{teil_name}", sharp_angle_deg=winkel)
        obj = bpy.data.objects.new(f"{prefix}_{teil_name}", mesh)
        bpy.context.collection.objects.link(obj)
        obj.parent = root
        obj.data.materials.append(material_fuer_teil(teil_name, info, schema, prefix))
        if teil_name == "display":
            # Quader-Kern 0.06 mm ins Geraet zuruecksetzen, damit das buendige Deckglas bei n=0 sauber liegt
            obj.location -= norm_front * (0.06 * MM)
        objekte[teil_name] = obj

    if "display" in objekte:
        glas = erstelle_display_deckglas_objekt(meta, bildschirm_pfad, emission_staerke, f"{prefix}_display_glas")
        glas.parent = root
        objekte["display_glas"] = glas

    return root, objekte, meta


# ---------------------------------------------------------------------------
# Kamera & Licht-Helfer
# ---------------------------------------------------------------------------

def setze_kamera(
    ort_m: tuple[float, float, float],
    ziel_m: tuple[float, float, float],
    brennweite_mm: float = 85.0,
    blende: float | None = 11.0,
    fokus_punkt_m: tuple[float, float, float] | None = None,
    lamellen: int = 9,
    shift_x: float = 0.0,
    shift_y: float = 0.0,
    ortho_scale: float | None = None,
) -> bpy.types.Object:
    cam_data = bpy.data.cameras.new("Kamera")
    cam_data.sensor_fit = "AUTO"
    cam_data.sensor_width = 36.0
    cam_data.sensor_height = 24.0
    cam_data.clip_start = 0.01
    cam_data.clip_end = 50.0
    cam_data.shift_x = shift_x
    cam_data.shift_y = shift_y

    if ortho_scale is not None:
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = ortho_scale
    else:
        cam_data.lens = brennweite_mm

    cam = bpy.data.objects.new("Kamera", cam_data)
    bpy.context.collection.objects.link(cam)
    cam.location = Vector(ort_m)

    richtung = Vector(ziel_m) - Vector(ort_m)
    # Sonderfall: senkrecht von oben oder unten auf Z (track_quat braucht stabiles Up)
    if abs(richtung.x) < 1e-6 and abs(richtung.y) < 1e-6:
        cam.rotation_euler = (0.0, 0.0, 0.0) if richtung.z < 0 else (math.pi, 0.0, 0.0)
    else:
        cam.rotation_euler = richtung.to_track_quat("-Z", "Y").to_euler()

    if blende is not None and ortho_scale is None:
        cam_data.dof.use_dof = True
        cam_data.dof.focus_distance = (
            (Vector(fokus_punkt_m) - Vector(ort_m)).length if fokus_punkt_m is not None else richtung.length
        )
        cam_data.dof.aperture_fstop = blende
        cam_data.dof.aperture_blades = lamellen
        cam_data.dof.aperture_ratio = 1.0

    bpy.context.scene.camera = cam
    return cam


def flaechenlicht(
    name: str,
    ort_m: tuple[float, float, float],
    ziel_m: tuple[float, float, float],
    leistung_w: float,
    groesse_x: float,
    groesse_y: float,
    farbe: tuple[float, float, float] = (1.0, 1.0, 1.0),
    spread_deg: float = 100.0,
) -> bpy.types.Object:
    ldata = bpy.data.lights.new(name, type="AREA")
    ldata.shape = "RECTANGLE"
    ldata.size = groesse_x
    ldata.size_y = groesse_y
    ldata.energy = leistung_w
    ldata.color = farbe
    ldata.spread = math.radians(spread_deg)

    lobj = bpy.data.objects.new(name, ldata)
    bpy.context.collection.objects.link(lobj)
    lobj.location = Vector(ort_m)
    richtung = Vector(ziel_m) - Vector(ort_m)
    lobj.rotation_euler = richtung.to_track_quat("-Z", "Y").to_euler()
    return lobj


def welt_hdri(
    hdri_datei: str,
    staerke: float = 0.20,
    rotation_z_deg: float = 0.0,
    hintergrund_rgb: list[float] | None = None,
    hintergrund_staerke: float = 1.0,
) -> None:
    world = bpy.data.worlds.new("Welt")
    bpy.context.scene.world = world
    nt = world.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputWorld")
    out.location = (600, 0)

    hdri_pfad = ASSETS_DIR / hdri_datei
    bg_env = nt.nodes.new("ShaderNodeBackground")
    bg_env.inputs["Strength"].default_value = staerke
    bg_env.location = (180, 120)

    if hdri_pfad.is_file():
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(rotation_z_deg))
        env = nt.nodes.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(hdri_pfad), check_existing=True)
        nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        nt.links.new(env.outputs["Color"], bg_env.inputs["Color"])
    else:
        bg_env.inputs["Color"].default_value = (0.8, 0.8, 0.82, 1.0)

    if hintergrund_rgb is not None:
        lp = nt.nodes.new("ShaderNodeLightPath")
        bg_cam = nt.nodes.new("ShaderNodeBackground")
        bg_cam.inputs["Color"].default_value = rgb_linear(hintergrund_rgb)
        bg_cam.inputs["Strength"].default_value = hintergrund_staerke
        mix = nt.nodes.new("ShaderNodeMixShader")
        nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
        nt.links.new(bg_env.outputs["Background"], mix.inputs[1])
        nt.links.new(bg_cam.outputs["Background"], mix.inputs[2])
        nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    else:
        nt.links.new(bg_env.outputs["Background"], out.inputs["Surface"])


# ---------------------------------------------------------------------------
# Studio-Umgebung (kalibriert: Graphit #3a3a3e, Front #161618, Weiss RAL 9003)
# ---------------------------------------------------------------------------

def _erstelle_hohlkehle(name: str, mat: bpy.types.Material, boden_z: float = 0.0, rot_z_deg: float = 0.0) -> bpy.types.Object:
    bm = bmesh.new()
    x0, x1 = -3.0, 3.0
    r = 1.25
    y_start = 0.85
    profil: list[tuple[float, float]] = [(-3.2, boden_z), (y_start, boden_z)]
    for i in range(1, 37):
        a = (math.pi / 2.0) * (i / 36)
        profil.append((y_start + r * math.sin(a), boden_z + r * (1.0 - math.cos(a))))
    profil.append((y_start + r, boden_z + r + 2.8))

    streifen = [(bm.verts.new((x0, y, z)), bm.verts.new((x1, y, z))) for y, z in profil]
    for (a0, a1), (b0, b1) in zip(streifen, streifen[1:]):
        f = bm.faces.new((a0, a1, b1, b0))
        f.smooth = True

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))
    obj.data.materials.append(mat)
    return obj


def baue_studio(
    schema: str,
    boden_z: float = 0.0,
    hohlkehle_rot_z: float = 0.0,
    fuer_explosion: bool = False,
) -> None:
    if fuer_explosion:
        # Ruhiger, absolut einfarbiger Hintergrund ohne Verlauf (helles Neutralgrau ~#e4e5e8 nach AgX)
        srgb_bg = [0.93, 0.935, 0.942]
        welt_hdri(
            "studio_small_09_2k.hdr",
            staerke=0.08,
            rotation_z_deg=115.0,
            hintergrund_rgb=srgb_bg,
            hintergrund_staerke=1.55,
        )
        flaechenlicht("ExpKey", (-1.20, -1.10, 0.90), (0.0, -0.05, 0.22), 14.5, 1.1, 0.8, (1.0, 0.995, 0.985), 88.0)
        flaechenlicht("ExpFill", (1.25, -0.75, 0.65), (0.0, -0.05, 0.22), 6.0, 1.1, 0.8, (0.96, 0.98, 1.0), 110.0)
        flaechenlicht("ExpRim", (0.25, 1.15, 0.88), (0.0, 0.0, 0.22), 7.0, 1.1, 0.35, (1.0, 1.0, 1.0), 75.0)
        return

    # Studio-Hohlkehle: fuer Kamera-Strahlen helles, ruhiges Studiograu (mit Kontrast auch fuer Weiss);
    # fuer Glanz- und Diffus-Reflexionen stark gedaempft -> kein Aufhellen von #161618 und #3a3a3e!
    srgb_grund = [0.74, 0.75, 0.765] if schema == "weiss" else [0.89, 0.895, 0.905]

    mat = bpy.data.materials.new("mat_studio_hohlkehle")
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    lp = nt.nodes.new("ShaderNodeLightPath")

    bsdf_vis = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf_vis.inputs["Base Color"].default_value = rgb_linear(srgb_grund)
    bsdf_vis.inputs["Roughness"].default_value = 0.96
    bsdf_vis.inputs["Specular IOR Level"].default_value = 0.02
    # Leichte Eigenhelligkeit nur fuer Kamera-Strahlen haelt die Hohlkehle ruhig-hell, ohne Licht auf das Geraet zu werfen
    bsdf_vis.inputs["Emission Color"].default_value = rgb_linear(srgb_grund)
    bsdf_vis.inputs["Emission Strength"].default_value = 0.22 if schema == "weiss" else 0.58

    bsdf_refl = nt.nodes.new("ShaderNodeBsdfDiffuse")
    bsdf_refl.inputs["Color"].default_value = rgb_linear([0.22, 0.225, 0.235])

    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
    nt.links.new(bsdf_refl.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf_vis.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])

    _erstelle_hohlkehle("StudioHohlkehle", mat, boden_z=boden_z, rot_z_deg=hohlkehle_rot_z)

    # Sehr dezentes Studio-HDRI -> saubere Tiefen, kein Grauschleier
    welt_hdri(
        "studio_small_09_2k.hdr",
        staerke=0.048,
        rotation_z_deg=118.0,
        hintergrund_rgb=srgb_grund,
        hintergrund_staerke=1.25 if schema == "graphit" else 0.88,
    )

    # Kalibrierte Studio-Softboxen: Graphit ~#3a3a3e, Front ~#161618, Signalweiss RAL 9003 ~#e0e2e5 ohne Ausbrennen
    flaechenlicht(
        "StudioKey",
        ort_m=(-1.05, -0.78, 0.58),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=5.1 if schema == "graphit" else 7.2,
        groesse_x=0.72,
        groesse_y=0.52,
        farbe=(1.0, 0.992, 0.985),
        spread_deg=78.0,
    )
    flaechenlicht(
        "StudioFill",
        ort_m=(1.05, -0.52, 0.44),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=2.0 if schema == "graphit" else 2.8,
        groesse_x=0.80,
        groesse_y=0.55,
        farbe=(0.97, 0.985, 1.0),
        spread_deg=105.0,
    )
    flaechenlicht(
        "StudioRim",
        ort_m=(0.15, 0.98, 0.56),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=2.9 if schema == "graphit" else 3.4,
        groesse_x=0.92,
        groesse_y=0.20,
        farbe=(1.0, 1.0, 1.0),
        spread_deg=68.0,
    )
    # Zarte, sehr weiche Glas-Reflexionskarte (0.055 W -> feiner Schimmer auf dem Glas, Inhalt 100 % klar!)
    flaechenlicht(
        "GlasGlanz",
        ort_m=(-0.58, 0.06, 1.18),
        ziel_m=(-0.03, -0.09, 0.03),
        leistung_w=0.055,
        groesse_x=0.35,
        groesse_y=0.85,
        farbe=(0.96, 0.98, 1.0),
        spread_deg=55.0,
    )


# ---------------------------------------------------------------------------
# USB-C-Kabel-Requisite fuer nah-usb-kabel
# ---------------------------------------------------------------------------

def erstelle_usb_kabel(meta: dict) -> bpy.types.Object:
    """Schlichter, massgenauer USB-C-Stecker mit mattschwarzem Kabel, exakt in usb_buchse eingesteckt."""
    ub = meta["geraet"]["usb_bbox_mm"]
    cx = ((ub["min"][0] + ub["max"][0]) * 0.5) * MM
    y_buchse_aussen = ub["max"][1] * MM       # 129.7 mm (0.3 mm hinter Rueckwand bei 130.0 mm)
    cz = ((ub["min"][2] + ub["max"][2]) * 0.5) * MM

    root = bpy.data.objects.new("USB_Kabel_Gruppe", None)
    bpy.context.collection.objects.link(root)

    mat_stecker_metall = mat_metall("mat_usbc_metall", [0.68, 0.69, 0.71], rauheit=0.22, bevel_mm=0.08)
    mat_stecker_pvc = _mat_einfach("mat_usbc_pvc", (0.09, 0.09, 0.095), rauheit=0.46)
    mat_kabel_mantel = _mat_einfach("mat_usbc_kabel", (0.075, 0.075, 0.080), rauheit=0.58)

    # 1. Metallischer Steckkragen (8.3 x 2.5 mm, geht 5 mm tief in die Buchse bis y_buchse_aussen + 0.5 mm)
    _quader_lokal = _quader(
        "USBC_Kragen",
        cx - 0.0041, cx + 0.0041,
        y_buchse_aussen - 0.0050, y_buchse_aussen + 0.0006,
        cz - 0.00125, cz + 0.00125,
        mat_stecker_metall, bevel_w=0.0008,
    )
    _quader_lokal.parent = root

    # 2. Abgerundeter mattschwarzer Steckergriff (11.4 x 6.4 x 21 mm, startet knapp ausserhalb der Wand)
    y0 = y_buchse_aussen + 0.0005
    y1 = y0 + 0.021
    griff = _quader(
        "USBC_Griff",
        cx - 0.0057, cx + 0.0057,
        y0, y1,
        cz - 0.0032, cz + 0.0032,
        mat_stecker_pvc, bevel_w=0.0022,
    )
    griff.parent = root

    # 3. Knickschutz (konisch, 10 mm lang)
    bpy.ops.mesh.primitive_cone_add(
        vertices=32, radius1=0.0028, radius2=0.0021, depth=0.011,
        location=(cx, y1 + 0.005, cz),
    )
    knick = bpy.context.active_object
    knick.name = "USBC_Knickschutz"
    knick.rotation_euler = (math.radians(-90.0), 0.0, 0.0)
    for p in knick.data.polygons:
        p.use_smooth = True
    knick.data.materials.append(mat_stecker_pvc)
    knick.parent = root

    # 4. Sanft auf den Studioboden abfallendes USB-C-Kabel (Bezier-Kurve, Ø 3.8 mm)
    curve_data = bpy.data.curves.new("USBC_Kabel_Kurve", type="CURVE")
    curve_data.dimensions = "3D"
    curve_data.bevel_depth = 0.0019
    curve_data.bevel_resolution = 8
    curve_data.resolution_u = 24
    spline = curve_data.splines.new("BEZIER")
    punkte = [
        (cx, y1 + 0.010, cz),
        (cx + 0.005, y1 + 0.042, cz - 0.003),
        (cx + 0.025, y1 + 0.085, 0.0020),
        (cx + 0.075, y1 + 0.145, 0.0020),
        (cx + 0.145, y1 + 0.190, 0.0020),
    ]
    spline.bezier_points.add(len(punkte) - 1)
    for bp, co in zip(spline.bezier_points, punkte):
        bp.co = Vector(co)
        bp.handle_left_type = "AUTO"
        bp.handle_right_type = "AUTO"

    kabel_obj = bpy.data.objects.new("USBC_Kabel", curve_data)
    bpy.context.collection.objects.link(kabel_obj)
    kabel_obj.data.materials.append(mat_kabel_mantel)
    kabel_obj.parent = root
    return root


# ---------------------------------------------------------------------------
# PBR-Texturen (CC0 Poly Haven) & ruhige moderne Kueche (Steinplatte + Putzwand)
# ---------------------------------------------------------------------------

def mat_pbr_polyhaven(
    name: str,
    stamm: str,
    scale: tuple[float, float, float] = (1.0, 1.0, 1.0),
    rot_deg: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rot_z_deg: float = 0.0,
    normal_staerke: float = 0.35,
    rough_mult: float = 1.0,
    color_gain: float = 1.0,
    color_sat: float = 1.0,
    coat: float = 0.0,
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = 0.28

    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = scale
    rx, ry, rz = rot_deg
    mp.inputs["Rotation"].default_value = (math.radians(rx), math.radians(ry), math.radians(rz + rot_z_deg))
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])

    diff_p = ASSETS_DIR / f"{stamm}_diff_2k.jpg"
    rough_p = ASSETS_DIR / f"{stamm}_rough_2k.jpg"
    nor_p = ASSETS_DIR / f"{stamm}_nor_gl_2k.jpg"

    if diff_p.is_file():
        tex_d = nt.nodes.new("ShaderNodeTexImage")
        tex_d.image = bpy.data.images.load(str(diff_p), check_existing=True)
        tex_d.image.colorspace_settings.name = "sRGB"
        tex_d.projection = "BOX"
        tex_d.projection_blend = 0.2
        nt.links.new(mp.outputs["Vector"], tex_d.inputs["Vector"])

        hsv = nt.nodes.new("ShaderNodeHueSaturation")
        hsv.inputs["Saturation"].default_value = color_sat
        hsv.inputs["Value"].default_value = color_gain
        nt.links.new(tex_d.outputs["Color"], hsv.inputs["Color"])
        nt.links.new(hsv.outputs["Color"], bsdf.inputs["Base Color"])

    if rough_p.is_file():
        tex_r = nt.nodes.new("ShaderNodeTexImage")
        tex_r.image = bpy.data.images.load(str(rough_p), check_existing=True)
        tex_r.image.colorspace_settings.name = "Non-Color"
        tex_r.projection = "BOX"
        tex_r.projection_blend = 0.2
        nt.links.new(mp.outputs["Vector"], tex_r.inputs["Vector"])

        mul = nt.nodes.new("ShaderNodeMath")
        mul.operation = "MULTIPLY"
        mul.use_clamp = True
        mul.inputs[1].default_value = rough_mult
        nt.links.new(tex_r.outputs["Color"], mul.inputs[0])
        nt.links.new(mul.outputs["Value"], bsdf.inputs["Roughness"])

    if nor_p.is_file():
        tex_n = nt.nodes.new("ShaderNodeTexImage")
        tex_n.image = bpy.data.images.load(str(nor_p), check_existing=True)
        tex_n.image.colorspace_settings.name = "Non-Color"
        tex_n.projection = "BOX"
        tex_n.projection_blend = 0.2
        nt.links.new(mp.outputs["Vector"], tex_n.inputs["Vector"])

        nmap = nt.nodes.new("ShaderNodeNormalMap")
        nmap.inputs["Strength"].default_value = normal_staerke
        nt.links.new(tex_n.outputs["Color"], nmap.inputs["Color"])
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def mat_steinplatte(name: str = "mat_steinplatte") -> bpy.types.Material:
    """Ruhige, matte helle Naturstein-/Quarz-Arbeitsplatte (feines Mineralbild, lenkt nicht vom Geraet ab)."""
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Specular IOR Level"].default_value = 0.42
    bsdf.inputs["Coat Weight"].default_value = 0.06
    bsdf.inputs["Coat Roughness"].default_value = 0.32

    tc = nt.nodes.new("ShaderNodeTexCoord")
    # Sehr ruhige, grosse Mineralwolken
    n_gross = nt.nodes.new("ShaderNodeTexNoise")
    n_gross.inputs["Scale"].default_value = 5.5
    n_gross.inputs["Detail"].default_value = 6.0
    n_gross.inputs["Roughness"].default_value = 0.62
    nt.links.new(tc.outputs["Object"], n_gross.inputs["Vector"])

    # Feines Quarz-Korn
    n_fein = nt.nodes.new("ShaderNodeTexNoise")
    n_fein.inputs["Scale"].default_value = 260.0
    n_fein.inputs["Detail"].default_value = 4.0
    nt.links.new(tc.outputs["Object"], n_fein.inputs["Vector"])

    mix_col = nt.nodes.new("ShaderNodeMix")
    mix_col.data_type = "RGBA"
    mix_col.inputs["A"].default_value = rgb_linear((0.56, 0.545, 0.52))
    mix_col.inputs["B"].default_value = rgb_linear((0.66, 0.645, 0.618))
    nt.links.new(n_gross.outputs["Fac"], mix_col.inputs["Factor"])

    mix_fein = nt.nodes.new("ShaderNodeMix")
    mix_fein.data_type = "RGBA"
    mix_fein.inputs["Factor"].default_value = 0.16
    mix_fein.inputs["B"].default_value = rgb_linear((0.48, 0.468, 0.448))
    nt.links.new(mix_col.outputs["Result"], mix_fein.inputs["A"])
    nt.links.new(mix_fein.outputs["Result"], bsdf.inputs["Base Color"])

    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.25
    mr.inputs["From Max"].default_value = 0.75
    mr.inputs["To Min"].default_value = 0.38
    mr.inputs["To Max"].default_value = 0.50
    nt.links.new(n_gross.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.00025
    nt.links.new(n_fein.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_keramik(name: str, srgb: tuple[float, float, float], rauheit: float = 0.30) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = rauheit
    bsdf.inputs["Specular IOR Level"].default_value = 0.48
    bsdf.inputs["Coat Weight"].default_value = 0.18
    bsdf.inputs["Coat Roughness"].default_value = 0.20

    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 180.0
    noise.inputs["Detail"].default_value = 4.0
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])

    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.inputs[1].default_value = 1800.0
    nt.links.new(sep.outputs["Z"], mul.inputs[0])
    sin = nt.nodes.new("ShaderNodeMath")
    sin.operation = "SINE"
    nt.links.new(mul.outputs["Value"], sin.inputs[0])

    mix = nt.nodes.new("ShaderNodeMath")
    mix.operation = "MULTIPLY_ADD"
    mix.inputs[1].default_value = 0.22
    nt.links.new(sin.outputs["Value"], mix.inputs[0])
    nt.links.new(noise.outputs["Fac"], mix.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.07
    bump.inputs["Distance"].default_value = 0.00022
    nt.links.new(mix.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_mehl(name: str = "mat_mehl") -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear((0.945, 0.922, 0.868))
    bsdf.inputs["Roughness"].default_value = 0.96
    bsdf.inputs["Specular IOR Level"].default_value = 0.12
    bsdf.inputs["Subsurface Weight"].default_value = 0.20
    bsdf.inputs["Subsurface Scale"].default_value = 0.0035

    tc = nt.nodes.new("ShaderNodeTexCoord")
    n1 = nt.nodes.new("ShaderNodeTexNoise")
    n1.inputs["Scale"].default_value = 75.0
    n1.inputs["Detail"].default_value = 8.0
    n1.inputs["Roughness"].default_value = 0.72
    nt.links.new(tc.outputs["Object"], n1.inputs["Vector"])

    n2 = nt.nodes.new("ShaderNodeTexNoise")
    n2.inputs["Scale"].default_value = 580.0
    n2.inputs["Detail"].default_value = 6.0
    nt.links.new(tc.outputs["Object"], n2.inputs["Vector"])

    add = nt.nodes.new("ShaderNodeMath")
    add.operation = "MULTIPLY_ADD"
    add.inputs[1].default_value = 0.35
    nt.links.new(n2.outputs["Fac"], add.inputs[0])
    nt.links.new(n1.outputs["Fac"], add.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.65
    bump.inputs["Distance"].default_value = 0.0014
    nt.links.new(add.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def _quader(
    name: str,
    x0: float, x1: float,
    y0: float, y1: float,
    z0: float, z1: float,
    mat: bpy.types.Material,
    bevel_w: float = 0.0015,
) -> bpy.types.Object:
    cx, cy, cz = (x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5
    sx, sy, sz = abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(cx, cy, cz))
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (sx, sy, sz)
    bpy.ops.object.transform_apply(scale=True)
    if bevel_w > 0:
        bev = obj.modifiers.new("Bevel", "BEVEL")
        bev.width = bevel_w
        bev.segments = 2
    obj.data.materials.append(mat)
    return obj


def _mat_einfach(
    name: str,
    srgb: tuple[float, float, float],
    rauheit: float = 0.45,
    metall: float = 0.0,
    coat: float = 0.0,
    coat_rough: float = 0.1,
    emission_srgb: tuple[float, float, float] | None = None,
    emission_staerke: float = 0.0,
) -> bpy.types.Material:
    mat, _, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = rauheit
    bsdf.inputs["Metallic"].default_value = metall
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = coat_rough
    if emission_srgb is not None and emission_staerke > 0:
        bsdf.inputs["Emission Color"].default_value = rgb_linear(emission_srgb)
        bsdf.inputs["Emission Strength"].default_value = emission_staerke
    return mat


def _drehkoerper(name: str, profil_rz: list[tuple[float, float]], segmente: int = 96) -> bpy.types.Object:
    bm = bmesh.new()
    ringe = []
    for r, z in profil_rz:
        if r <= 1e-6:
            ringe.append([bm.verts.new((0.0, 0.0, z))])
        else:
            ringe.append([
                bm.verts.new((r * math.cos(2.0 * math.pi * i / segmente), r * math.sin(2.0 * math.pi * i / segmente), z))
                for i in range(segmente)
            ])
    for r0, r1 in zip(ringe, ringe[1:]):
        if len(r0) == 1 and len(r1) == segmente:
            for i in range(segmente):
                bm.faces.new((r0[0], r1[i], r1[(i + 1) % segmente]))
        elif len(r0) == segmente and len(r1) == 1:
            for i in range(segmente):
                bm.faces.new((r0[i], r1[0], r0[(i + 1) % segmente]))
        elif len(r0) == segmente and len(r1) == segmente:
            for i in range(segmente):
                j = (i + 1) % segmente
                bm.faces.new((r0[i], r0[j], r1[j], r1[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        f.smooth = True
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def erstelle_schuessel_mit_mehl(
    ort_m: tuple[float, float, float],
    mit_mehl: bool = True,
    skalierung: float = 1.0,
    farbe_srgb: tuple[float, float, float] = (0.28, 0.27, 0.26),
    flaches_mehl: bool = True,
    name_prefix: str = "Schuessel",
) -> bpy.types.Object:
    """Schlichte matte Steinzeug-Schuessel (Boden z=0 lokal) mit realistischer flacher 320-g-Mehlmenge."""
    root = bpy.data.objects.new(name_prefix, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    # Offene, flachere Ruehrschuessel (oben Ø ~162 mm, unten Ø ~104 mm, Hoehe ~60 mm -> man sieht das Mehl sofort!)
    s = skalierung
    profil = [
        (0.000 * s, 0.000 * s),
        (0.050 * s, 0.000 * s),
        (0.055 * s, 0.004 * s),
        (0.066 * s, 0.015 * s),
        (0.076 * s, 0.034 * s),
        (0.081 * s, 0.054 * s),
        (0.082 * s, 0.060 * s),
        (0.079 * s, 0.061 * s),
        (0.077 * s, 0.058 * s),
        (0.074 * s, 0.044 * s),
        (0.068 * s, 0.028 * s),
        (0.057 * s, 0.014 * s),
        (0.046 * s, 0.008 * s),
        (0.000 * s, 0.007 * s),
    ]
    schuessel = _drehkoerper(f"{name_prefix}_Keramik", profil, segmente=96)
    schuessel.parent = root
    schuessel.data.materials.append(mat_keramik(f"mat_{name_prefix}", farbe_srgb, rauheit=0.34))

    if mit_mehl:
        bm = bmesh.new()
        ringe_n = 28
        seg_n = 72
        # 320 g Mehl = flache, leicht unebene Schicht in der mittleren Schuessel
        # Innenradius der Schuessel bei z=0.036*s ist 0.0715*s; r_max=0.0675*s bleibt sicher innerhalb der Wand!
        r_max = 0.0675 * s
        z_rand = (0.035 if flaches_mehl else 0.041) * s
        z_gipfel = (0.047 if flaches_mehl else 0.053) * s

        zentrum = bm.verts.new((0.0, 0.0, z_gipfel))
        ringe = []
        for ir in range(1, ringe_n + 1):
            t = ir / ringe_n
            r = r_max * t
            ring = []
            for j in range(seg_n):
                a = 2.0 * math.pi * j / seg_n
                basis = z_rand + (z_gipfel - z_rand) * (math.cos(t * math.pi * 0.5) ** 1.45)
                daempf = (t * t) * ((1.0 - t) ** 0.75)
                asym = (
                    0.0085 * s * daempf * math.sin(a * 2.0 + 0.7)
                    + 0.0055 * s * daempf * math.cos(a * 3.0 - 0.8)
                    + 0.0032 * s * daempf * math.sin(a * 5.0 + t * 4.0)
                )
                z = basis + asym
                # Am aeussersten Rand sanft an die Innenwand anschmiegen (niemals durchdringen!)
                if t > 0.88:
                    z -= 0.003 * s * ((t - 0.88) / 0.12)
                ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z)))
            ringe.append(ring)

        for j in range(seg_n):
            bm.faces.new((zentrum, ringe[0][j], ringe[0][(j + 1) % seg_n]))
        for r0, r1 in zip(ringe, ringe[1:]):
            for j in range(seg_n):
                jn = (j + 1) % seg_n
                bm.faces.new((r0[j], r1[j], r1[jn], r0[jn]))

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for f in bm.faces:
            f.smooth = True

        mmesh = bpy.data.meshes.new(f"{name_prefix}_Mehl")
        bm.to_mesh(mmesh)
        bm.free()
        mehl_obj = bpy.data.objects.new(f"{name_prefix}_Mehl", mmesh)
        bpy.context.collection.objects.link(mehl_obj)
        mehl_obj.parent = root
        mehl_obj.data.materials.append(mat_mehl())

    return root


def erstelle_brett(
    ort_m: tuple[float, float, float],
    rot_z_deg: float = 0.0,
    breite: float = 0.22,
    tiefe: float = 0.16,
    dicke: float = 0.016,
    name: str = "Holzbrett",
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(ort_m[0], ort_m[1], ort_m[2] + dicke / 2))
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (breite, tiefe, dicke)
    bpy.ops.object.transform_apply(scale=True)
    obj.rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))

    bev = obj.modifiers.new("Bevel", "BEVEL")
    bev.width = 0.0028
    bev.segments = 4
    for p in obj.data.polygons:
        p.use_smooth = True

    mat = mat_pbr_polyhaven(
        f"mat_{name}",
        "oak_veneer_01",
        scale=(3.2, 3.2, 3.2),
        rot_z_deg=90.0,
        normal_staerke=0.22,
        rough_mult=1.02,
        color_gain=0.72,
        color_sat=0.72,
    )
    obj.data.materials.append(mat)
    return obj


def erstelle_loeffel(
    ort_m: tuple[float, float, float],
    rot_z_deg: float = 0.0,
    name: str = "Holzloeffel",
) -> bpy.types.Object:
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)
    root.rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))

    mat_holz = mat_pbr_polyhaven(
        f"mat_{name}",
        "oak_veneer_01",
        scale=(4.0, 4.0, 4.0),
        normal_staerke=0.18,
        rough_mult=0.98,
        color_gain=0.80,
        color_sat=0.75,
    )

    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.0036, depth=0.115, location=(-0.022, 0.0, 0.0036))
    stiel = bpy.context.active_object
    stiel.name = f"{name}_Stiel"
    stiel.rotation_euler = (0.0, math.radians(90.0), 0.0)
    stiel.scale = (0.72, 1.0, 1.0)
    bpy.ops.object.transform_apply(rotation=True, scale=True)
    for p in stiel.data.polygons:
        p.use_smooth = True
    stiel.data.materials.append(mat_holz)
    stiel.parent = root

    bpy.ops.mesh.primitive_uv_sphere_add(segments=36, ring_count=20, radius=1.0, location=(0.054, 0.0, 0.0050))
    laffe = bpy.context.active_object
    laffe.name = f"{name}_Laffe"
    laffe.scale = (0.026, 0.0165, 0.0050)
    bpy.ops.object.transform_apply(scale=True)
    for v in laffe.data.vertices:
        if v.co.z > 0.0050:
            r2 = (v.co.x - 0.054) ** 2 / (0.024 ** 2) + (v.co.y ** 2) / (0.0145 ** 2)
            v.co.z = 0.0050 - 0.0019 * max(0.0, 1.0 - r2)
    laffe.data.update()
    for p in laffe.data.polygons:
        p.use_smooth = True
    laffe.data.materials.append(mat_holz)
    laffe.parent = root
    return root


def _erstelle_pflanze(ort_m: tuple[float, float, float], skalierung: float = 1.0, name: str = "Kuechenpflanze") -> None:
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    s = skalierung
    profil_topf = [
        (0.0, 0.0), (0.036 * s, 0.0), (0.044 * s, 0.015 * s), (0.046 * s, 0.068 * s),
        (0.043 * s, 0.072 * s), (0.038 * s, 0.072 * s), (0.036 * s, 0.056 * s), (0.0, 0.056 * s),
    ]
    topf = _drehkoerper(f"{name}_Topf", profil_topf, segmente=48)
    topf.parent = root
    topf.data.materials.append(mat_keramik(f"mat_{name}_topf", (0.24, 0.23, 0.22), rauheit=0.55))

    mat_blatt = _mat_einfach(f"mat_{name}_blatt", (0.20, 0.29, 0.15), rauheit=0.52, coat=0.06, coat_rough=0.35)
    for i in range(18):
        winkel = (2.0 * math.pi * i / 18.0) + (i % 3) * 0.22
        neig = math.radians(22.0 + (i % 4) * 14.0)
        laenge = (0.065 + (i % 3) * 0.022) * s
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=1.0)
        bl = bpy.context.active_object
        bl.name = f"{name}_Blatt_{i}"
        bl.scale = (0.008 * s, 0.003 * s, laenge * 0.5)
        bpy.ops.object.transform_apply(scale=True)
        bl.location = (math.cos(winkel) * 0.022 * s, math.sin(winkel) * 0.022 * s, 0.062 * s + laenge * 0.36)
        bl.rotation_euler = (neig * math.sin(winkel), -neig * math.cos(winkel), winkel)
        for p in bl.data.polygons:
            p.use_smooth = True
        bl.data.materials.append(mat_blatt)
        bl.parent = root


def _erstelle_keramik_flasche(ort_m: tuple[float, float, float], hoehe: float, radius: float, srgb, name: str) -> None:
    h, r = hoehe, radius
    profil = [
        (0.0, 0.0), (r * 0.92, 0.0), (r, h * 0.08), (r, h * 0.68),
        (r * 0.85, h * 0.78), (r * 0.34, h * 0.86), (r * 0.34, h * 0.98), (r * 0.26, h), (0.0, h),
    ]
    obj = _drehkoerper(name, profil, segmente=48)
    obj.location = Vector(ort_m)
    obj.data.materials.append(mat_keramik(f"mat_{name}", srgb, rauheit=0.45))


def _erstelle_stehendes_brett(ort_m: tuple[float, float, float], rot_z_deg: float = -5.0) -> None:
    mat = mat_pbr_polyhaven(
        "mat_stehbrett",
        "oak_veneer_01",
        scale=(3.0, 3.0, 3.0),
        rot_deg=(0.0, 0.0, 0.0),
        normal_staerke=0.22,
        rough_mult=1.02,
        color_gain=0.72,
        color_sat=0.74,
    )
    root = bpy.data.objects.new("Stehbrett", None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)
    root.rotation_euler = (math.radians(-8.5), 0.0, math.radians(rot_z_deg))
    b = _quader("Stehbrett_Platte", -0.09, 0.09, -0.008, 0.008, 0.0, 0.25, mat, bevel_w=0.004)
    b.parent = root
    g = _quader("Stehbrett_Griff", -0.019, 0.019, -0.007, 0.007, 0.244, 0.32, mat, bevel_w=0.004)
    g.parent = root


def baue_kuechenumgebung() -> None:
    """Moderne, ruhige L-Kueche: helle matte Naturstein-Arbeitsplatte, schlichte mineralische Rueckwand,
    matt-anthrazite grifflose Schraenke, dezente warme Unterbau-LED, Induktionskochfeld und klares Tageslicht."""
    mat_platte = mat_steinplatte("mat_arbeitsplatte")
    mat_rueckwand = mat_pbr_polyhaven(
        "mat_nische_putz",
        "beige_wall_001",
        scale=(1.2, 1.2, 1.2),
        normal_staerke=0.18,
        rough_mult=1.12,
        color_gain=0.72,
        color_sat=0.35,
    )
    mat_schrank = _mat_einfach("mat_schrank_anthrazit", (0.11, 0.11, 0.115), rauheit=0.50)
    mat_fuge = _mat_einfach("mat_schrank_fuge", (0.022, 0.022, 0.024), rauheit=0.68)
    mat_decke = _mat_einfach("mat_decke", (0.90, 0.89, 0.87), rauheit=0.88)
    mat_kochfeld = _mat_einfach("mat_kochfeld", (0.012, 0.012, 0.014), rauheit=0.025, coat=1.0, coat_rough=0.015)
    mat_kochzone = _mat_einfach("mat_kochzone", (0.38, 0.38, 0.40), rauheit=0.18)
    mat_ofen_glas = _mat_einfach("mat_ofen_glas", (0.014, 0.014, 0.016), rauheit=0.03, coat=1.0, coat_rough=0.018)
    mat_armatur = _mat_einfach("mat_armatur_schwarz", (0.04, 0.04, 0.042), rauheit=0.28, metall=0.85)
    mat_led_warm = _mat_einfach(
        "mat_led_warm", (1.0, 0.88, 0.68), rauheit=0.2, emission_srgb=(1.0, 0.80, 0.50), emission_staerke=11.0
    )

    # 1. Helle matte Naturstein-Arbeitsplatte (Oberkante exakt z = 0.0)
    _quader("Arbeitsplatte_Haupt", -1.65, 0.92, -0.22, 0.44, -0.038, 0.000, mat_platte, bevel_w=0.0022)
    _quader("Arbeitsplatte_Links", -1.65, -0.98, -1.85, -0.219, -0.038, 0.000, mat_platte, bevel_w=0.0022)

    # 2. Schlichte mineralische Nischenrueckwand (z = 0.0 .. 0.52 m)
    _quader("Nische_Hinten", -1.65, 0.92, 0.422, 0.445, 0.000, 0.522, mat_rueckwand, bevel_w=0.001)
    _quader("Nische_Links_Ecke", -1.65, -1.628, -0.45, 0.445, 0.000, 0.522, mat_rueckwand, bevel_w=0.001)

    # 3. Unterschraenke (grifflos matt-anthrazit)
    _quader("Unterschrank_Korpus", -1.62, 0.92, -0.19, 0.42, -0.88, -0.038, mat_fuge, bevel_w=0.0)
    for i, (xa, xb) in enumerate(((-0.96, -0.35), (-0.346, 0.28), (0.284, 0.916))):
        _quader(f"Unterschrank_Oben_{i}", xa, xb, -0.212, -0.190, -0.34, -0.066, mat_schrank, bevel_w=0.0012)
        _quader(f"Unterschrank_Unten_{i}", xa, xb, -0.212, -0.190, -0.78, -0.365, mat_schrank, bevel_w=0.0012)
    _quader("Unterschrank_Links", -1.62, -1.00, -1.82, -0.22, -0.88, -0.066, mat_schrank, bevel_w=0.0012)

    # 4. Oberschraenke (grifflos matt-anthrazit, z = 0.52 .. 1.20 m)
    _quader("Oberschrank_Korpus", -1.58, 0.92, 0.08, 0.445, 0.520, 1.205, mat_fuge, bevel_w=0.0)
    tuer_xs = (-1.58, -0.955, -0.33, 0.295, 0.92)
    for i in range(4):
        _quader(
            f"Oberschrank_Tuer_{i}",
            tuer_xs[i] + 0.002, tuer_xs[i + 1] - 0.002,
            0.062, 0.084, 0.520, 1.205, mat_schrank, bevel_w=0.0012,
        )
    _quader("Deckenblende", -1.58, 2.15, 0.062, 0.445, 1.208, 1.46, mat_schrank, bevel_w=0.001)

    # Dezente warme LED-Unterbau-Lichtleiste
    _quader("LED_Unterbau_Profil", -1.52, 0.90, 0.365, 0.382, 0.515, 0.520, mat_led_warm, bevel_w=0.0)
    flaechenlicht("LED_Nische_L", (-0.55, 0.35, 0.506), (-0.55, 0.42, 0.14), 8.5, 1.25, 0.03, (1.0, 0.78, 0.48), 105.0)
    flaechenlicht("LED_Nische_R", (0.45, 0.35, 0.506), (0.45, 0.42, 0.14), 8.5, 0.95, 0.03, (1.0, 0.78, 0.48), 105.0)

    # 5. Hochschrank rechts mit Backofen
    _quader("Hochschrank_Korpus", 0.92, 2.15, -0.19, 0.445, -0.88, 1.208, mat_fuge, bevel_w=0.0)
    _quader("Ofen_Auszug", 0.924, 1.516, -0.212, -0.190, -0.82, 0.008, mat_schrank, bevel_w=0.0012)
    _quader("Backofen_Rahmen", 0.926, 1.514, -0.214, -0.190, 0.012, 0.595, mat_ofen_glas, bevel_w=0.002)
    _quader("Backofen_Griff", 0.975, 1.465, -0.246, -0.232, 0.460, 0.476, mat_armatur, bevel_w=0.002)
    _quader("Kuehlschrank_Tuer", 1.524, 2.146, -0.212, -0.190, -0.82, 0.60, mat_schrank, bevel_w=0.0012)

    # 6. Flaechenbuendiges schwarzes Induktionskochfeld rechts im Hintergrund
    _quader("Induktionskochfeld", 0.16, 0.76, -0.10, 0.34, -0.002, 0.0010, mat_kochfeld, bevel_w=0.0008)
    for i, (kx, ky, kr) in enumerate(((0.31, 0.03, 0.075), (0.31, 0.21, 0.065), (0.60, 0.04, 0.085), (0.60, 0.22, 0.065))):
        bpy.ops.mesh.primitive_torus_add(
            major_radius=kr, minor_radius=0.0007, major_segments=48, minor_segments=8, location=(kx, ky, 0.0012)
        )
        kz = bpy.context.active_object
        kz.name = f"Kochzone_{i}"
        kz.scale = (1.0, 1.0, 0.15)
        bpy.ops.object.transform_apply(scale=True)
        kz.data.materials.append(mat_kochzone)

    # 7. Wenige ruhige Akzente im Hintergrund (Holzbrett angelehnt, dunkle Keramikdose, kleine Pflanze)
    _erstelle_stehendes_brett((0.83, 0.36, 0.0), rot_z_deg=-5.0)
    _erstelle_keramik_flasche((0.85, 0.19, 0.0), hoehe=0.115, radius=0.036, srgb=(0.20, 0.20, 0.21), name="KaffeeDose")
    _erstelle_keramik_flasche((-0.94, 0.31, 0.0), hoehe=0.140, radius=0.035, srgb=(0.24, 0.23, 0.22), name="EckenVase")
    _erstelle_keramik_flasche((-0.85, 0.33, 0.0), hoehe=0.108, radius=0.027, srgb=(0.64, 0.61, 0.58), name="EckenFlasche")
    _erstelle_pflanze((-1.03, 0.28, 0.0), skalierung=1.0, name="EckenPflanze")

    # Decke & linke Wand
    _quader("KuechenDecke", -2.2, 2.4, -2.8, 0.6, 1.46, 1.50, mat_decke, bevel_w=0.0)
    _quader("Wand_Links", -1.68, -1.65, -2.10, 0.50, -0.88, 1.46, mat_rueckwand, bevel_w=0.0)

    # 8. Kalibriertes natuerliches Kuechen-Tageslicht von links-vorn (kein Ausbrennen, sattes Graphit & Schwarz)
    welt_hdri("lebombo_2k.hdr", staerke=0.14, rotation_z_deg=115.0)

    flaechenlicht(
        "FensterTageslicht",
        ort_m=(-1.32, -0.88, 0.62),
        ziel_m=(-0.38, 0.02, 0.04),
        leistung_w=16.5,
        groesse_x=1.05,
        groesse_y=0.78,
        farbe=(0.94, 0.97, 1.0),
        spread_deg=85.0,
    )
    # Weiches Aufhelllicht schraeg vorn-rechts auf die Waage (haelt Graphit & Schwarz sauber differenziert)
    flaechenlicht(
        "KuecheGeraetFill",
        ort_m=(0.35, -0.85, 0.58),
        ziel_m=(-0.38, 0.02, 0.04),
        leistung_w=4.5,
        groesse_x=0.95,
        groesse_y=0.65,
        farbe=(1.0, 0.96, 0.90),
        spread_deg=110.0,
    )


# ---------------------------------------------------------------------------
# Szenen-Definitionen (alle 23 Bilder)
# ---------------------------------------------------------------------------

def richte_szene_ein(args: argparse.Namespace) -> None:
    szene = args.szene
    schema = args.schema
    variante = args.variante
    bild1 = loese_bildschirm_pfad(args.bildschirm)
    bild2 = loese_bildschirm_pfad(args.bildschirm2)

    # --- 1. STUDIO-PRODUKTBILDER ---
    if szene == "studio-dreiviertel":
        baue_studio(schema, hohlkehle_rot_z=30.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.40, -0.68, 0.42), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=85.0, blende=11.0)

    elif szene == "studio-vorn":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        # Rim-Licht daempfen, damit die flach gesehene Wiegeplatte von genau vorn nicht hell spiegelt
        rim = bpy.data.objects.get("StudioRim")
        if rim is not None and schema == "graphit":
            rim.data.energy = 0.85
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.0, -0.71, 0.31), ziel_m=(0.0, -0.015, 0.030), brennweite_mm=90.0, blende=11.0)

    elif szene == "studio-seite":
        # Waage um -90 Grad drehen und gerade von vorn fotografieren -> Hohlkehle liegt nahtlos beleuchtet dahinter!
        baue_studio(schema, hohlkehle_rot_z=0.0)
        root, _, _ = lade_waage(variante, schema, bild1, emission_staerke=1.30)
        root.rotation_euler = (0.0, 0.0, math.radians(-90.0))
        setze_kamera(ort_m=(-0.005, -1.02, 0.048), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=105.0, blende=14.0)

    elif szene == "studio-oben":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.0, -0.045, 1.24), ziel_m=(0.0, 0.0, 0.030), brennweite_mm=92.0, blende=14.0)

    elif szene == "studio-hinten-unten":
        baue_studio(schema, hohlkehle_rot_z=33.0)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        h_platte = meta["geraet"]["hoehe"] * MM
        root.rotation_euler = (math.radians(180.0), 0.0, math.radians(32.0))
        root.location = (0.0, 0.0, h_platte)
        flaechenlicht("BodenAkzent", (0.55, -0.58, 0.45), (0.0, 0.0, 0.03), 2.2, 0.55, 0.45, spread_deg=90.0)
        setze_kamera(ort_m=(0.43, -0.66, 0.37), ziel_m=(0.0, 0.005, 0.028), brennweite_mm=85.0, blende=11.0)

    elif szene == "studio-unten":
        # Gerade von unten auf die aufgeraeumte Unterseite (vollstaendig im Bild mit ruhigem Rand)
        baue_studio(schema, hohlkehle_rot_z=0.0)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        h_platte = meta["geraet"]["hoehe"] * MM
        root.rotation_euler = (math.radians(180.0), 0.0, 0.0)
        root.location = (0.0, 0.0, h_platte)
        flaechenlicht("UntenStreif", (-0.72, 0.45, 0.52), (0.0, 0.0, 0.05), 4.2, 0.78, 0.45, spread_deg=82.0)
        setze_kamera(ort_m=(0.0, 0.0, 1.28), ziel_m=(0.0, 0.0, 0.056), brennweite_mm=92.0, blende=16.0)

    # --- 2. NAHAUFNAHMEN ---
    elif szene == "nah-display-knopf":
        baue_studio(schema, hohlkehle_rot_z=15.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.45)
        d_mitte = Vector(meta["display"]["glas_mitte"]) * MM
        k_mitte = Vector(meta["geraet"]["knopf_mitte_front"]) * MM
        ziel = d_mitte.lerp(k_mitte, 0.44)
        setze_kamera(ort_m=(0.115, -0.455, 0.255), ziel_m=tuple(ziel), brennweite_mm=100.0, blende=8.0, fokus_punkt_m=tuple(ziel))

    elif szene == "nah-fuge-platte":
        baue_studio(schema, hohlkehle_rot_z=45.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        knick_y = meta["geraet"]["knick_y_gespiegelt"] * MM
        deck_z = meta["geraet"]["deck_hoehe"] * MM
        ziel = (0.068, knick_y + 0.018, deck_z + 0.002)
        flaechenlicht("FugenStreif", (0.48, 0.42, 0.34), ziel, 2.0, 0.40, 0.20, spread_deg=65.0)
        setze_kamera(ort_m=(0.275, -0.260, 0.152), ziel_m=ziel, brennweite_mm=105.0, blende=8.0, fokus_punkt_m=ziel)

    elif szene == "nah-fuge-front":
        # Nahaufnahme der buendigen 0,2-mm-Fuge zwischen schwarzer Front-Haube und Graphit-Gehaeuse
        baue_studio(schema, hohlkehle_rot_z=38.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        knick_y = meta["geraet"]["knick_y_gespiegelt"] * MM
        deck_z = meta["geraet"]["deck_hoehe"] * MM
        ziel = (0.088, knick_y - 0.010, deck_z - 0.014)
        flaechenlicht("FrontFugeStreif", (0.52, -0.10, 0.42), ziel, 1.8, 0.35, 0.25, spread_deg=70.0)
        setze_kamera(ort_m=(0.270, -0.255, 0.145), ziel_m=ziel, brennweite_mm=105.0, blende=8.0, fokus_punkt_m=ziel)

    elif szene == "nah-drehknopf":
        baue_studio(schema, hohlkehle_rot_z=35.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        k_oben = Vector(meta["geraet"]["knopf_oberkante"]) * MM
        k_front = Vector(meta["geraet"]["knopf_mitte_front"]) * MM
        ziel = k_front.lerp(k_oben, 0.42)
        flaechenlicht("KnopfStreif", (0.46, -0.05, 0.26), tuple(ziel), 1.6, 0.28, 0.22, spread_deg=65.0)
        setze_kamera(ort_m=(0.195, -0.270, 0.155), ziel_m=tuple(ziel), brennweite_mm=105.0, blende=7.1, fokus_punkt_m=tuple(ziel))

    elif szene in ("nah-usb-offen", "nah-usb-kabel"):
        # Nahaufnahme der Rueckwand mit engem waagerechtem USB-C-Langloch (ohne und mit eingestecktem Kabel)
        baue_studio(schema, hohlkehle_rot_z=180.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        usb_p = Vector(meta["geraet"]["usb_mitte"]) * MM
        ziel = (usb_p.x, 0.130, usb_p.z)

        # Kalibriertes Licht auf die Rueckwand (dunkles Graphit #3a3a3e statt hellgrau!)
        flaechenlicht("UsbKey", (-0.42, 0.68, 0.48), ziel, 3.6, 0.65, 0.45, (1.0, 0.992, 0.985), 80.0)
        flaechenlicht("UsbFill", (0.58, 0.58, 0.34), ziel, 1.3, 0.60, 0.40, (0.96, 0.985, 1.0), 100.0)

        if szene == "nah-usb-kabel":
            erstelle_usb_kabel(meta)
            setze_kamera(
                ort_m=(usb_p.x - 0.135, 0.375, 0.095),
                ziel_m=(usb_p.x + 0.018, 0.148, usb_p.z + 0.002),
                brennweite_mm=95.0,
                blende=7.1,
                fokus_punkt_m=ziel,
            )
        else:
            setze_kamera(
                ort_m=(usb_p.x - 0.072, 0.295, 0.060),
                ziel_m=ziel,
                brennweite_mm=100.0,
                blende=8.0,
                fokus_punkt_m=ziel,
            )

    # --- 3. EXPLOSIONSBILD (zwei klare Achsen, ruhiger einfarbiger Hintergrund ohne Verlauf) ---
    elif szene == "explosion":
        baue_studio(schema, fuer_explosion=True)
        _, objekte, meta = lade_waage(variante, schema, bild1, alle_teile=True, emission_staerke=1.45)

        # Achse 1: streng senkrecht (+Z)
        # Achse 2: streng senkrecht zur 30°-Front (fn = front_normale_aussen = (0, -0.5, +0.866025))
        fn = Vector(meta["geraet"]["front_normale_aussen"]).normalized()
        z_geh = 0.232

        versatz: dict[str, Vector] = {
            # Senkrechte Hauptachse (exakt ueber dem Einbauort)
            "fuesse": Vector((0.0, 0.0, -0.028)),
            "kappen": Vector((0.0, 0.0, -0.015)),
            "m6_fest": Vector((0.0, 0.0, -0.010)),
            "boden": Vector((0.0, 0.0, 0.0)),
            "kabel_zelle": Vector((0.0, 0.0, 0.001)),
            "kabel_akku": Vector((0.0, 0.0, 0.001)),
            "kabel_rueck": Vector((0.0, 0.0, 0.001)),
            "anschlagschraube": Vector((0.0, 0.0, 0.014)),
            "fangbolzen": Vector((0.0, 0.0, 0.015)),
            "alu_fest": Vector((0.0, 0.0, 0.025)),
            # Rueckplatine und Akku an ihrem Ort ueber dem Boden
            "rueckplatine": Vector((0.0, 0.0, 0.040)),
            "usb_buchse": Vector((0.0, 0.0, 0.040)),
            "akku": Vector((0.0, 0.0, 0.038)),
            "akkupolster": Vector((0.0, 0.0, 0.056)),
            "akkudeckel": Vector((0.0, 0.0, 0.070)),
            # Wiegezelle -> Traeger -> Gehaeuse -> Knickdichtung -> Kragen -> Magnete -> Platte
            "zelle_fest": Vector((0.0, 0.0, 0.086)),
            "zelle_mitte": Vector((0.0, 0.0, 0.086)),
            "zelle_last": Vector((0.0, 0.0, 0.086)),
            "alu_last": Vector((0.0, 0.0, 0.120)),
            "m6_last": Vector((0.0, 0.0, 0.134)),
            "traeger": Vector((0.0, 0.0, 0.150)),
            "gehaeuse": Vector((0.0, 0.0, z_geh)),
            "knickdichtung": Vector((0.0, 0.0, z_geh + 0.032)),
            "kragen": Vector((0.0, 0.0, 0.292)),
            "magnete": Vector((0.0, 0.0, 0.318)),
            "platte": Vector((0.0, 0.0, 0.344)),
            # Zweite Achse: streng senkrecht zur 30°-Front (von innen nach aussen entlang +fn)
            "platine": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "bauteile": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "loetseite": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "drehgeber": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "stecker_zelle": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "stecker_rueck": Vector((0.0, 0.0, z_geh)) + fn * 0.095,
            "klemmrahmen": Vector((0.0, 0.0, z_geh)) + fn * 0.148,
            "display": Vector((0.0, 0.0, z_geh)) + fn * 0.198,
            "display_glas": Vector((0.0, 0.0, z_geh)) + fn * 0.198,
            "displaykabel": Vector((0.0, 0.0, z_geh)) + fn * 0.198,
            "dichtband": Vector((0.0, 0.0, z_geh)) + fn * 0.244,
            "front": Vector((0.0, 0.0, z_geh)) + fn * 0.286,
            "achsbund": Vector((0.0, 0.0, z_geh)) + fn * 0.326,
            "drehknopf": Vector((0.0, 0.0, z_geh)) + fn * 0.366,
        }
        for name, obj in objekte.items():
            if name in versatz:
                obj.location += versatz[name]

        setze_kamera(ort_m=(1.58, -1.65, 0.79), ziel_m=(-0.03, -0.095, 0.255), brennweite_mm=78.0, blende=16.0)

    # --- 4. MARKETINGBILDER IN DER RUHIGEN MODERNEN KUECHE (Waage nah & gross im Fokus!) ---
    elif szene == "kueche-abwiegen":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-18.0))
        root.location = (-0.42, 0.03, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location
        # Dunkle Steinzeug-Schuessel mit flacher, deutlich sichtbarer 320-g-Mehlmenge!
        erstelle_schuessel_mit_mehl(
            tuple(p_welt), mit_mehl=True, skalierung=0.88, farbe_srgb=(0.18, 0.175, 0.17), flaches_mehl=True
        )
        erstelle_brett((-0.73, 0.10, 0.0), rot_z_deg=6.0, breite=0.20, tiefe=0.15, dicke=0.016)
        erstelle_loeffel((-0.69, 0.06, 0.016), rot_z_deg=-18.0)

        # Nah & etwas hoeher (48 mm f/3.2): Waage gross & scharf, Mehl in der Schuessel klar sichtbar!
        setze_kamera(
            ort_m=(-0.60, -0.52, 0.34),
            ziel_m=(-0.37, 0.04, 0.062),
            brennweite_mm=48.0,
            blende=3.2,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-schraeg-oben":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-10.0))
        root.location = (-0.42, 0.04, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location

        erstelle_brett((-0.11, 0.10, 0.0), rot_z_deg=-5.0, breite=0.22, tiefe=0.17, dicke=0.016)
        erstelle_schuessel_mit_mehl(
            (-0.08, 0.135, 0.016), mit_mehl=True, skalierung=0.46, farbe_srgb=(0.18, 0.175, 0.17),
            flaches_mehl=False, name_prefix="KleineSchale",
        )
        erstelle_loeffel((-0.14, 0.052, 0.016), rot_z_deg=14.0)

        setze_kamera(
            ort_m=(-0.54, -0.52, 0.46),
            ziel_m=(-0.29, 0.04, 0.030),
            brennweite_mm=45.0,
            blende=3.5,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-beide-farben":
        baue_kuechenumgebung()
        r1, _, _ = lade_waage(variante, "graphit", bild1, emission_staerke=1.55, prefix="waage_graphit")
        r1.location = (-0.44, 0.02, 0.0)
        r1.rotation_euler = (0.0, 0.0, math.radians(-4.0))

        r2, _, _ = lade_waage(variante, "weiss", bild2, emission_staerke=1.55, prefix="waage_weiss")
        r2.location = (-0.16, 0.045, 0.0)
        r2.rotation_euler = (0.0, 0.0, math.radians(-16.0))

        # Beide Waagen vollstaendig im Bild mit ruhigem Rand links und rechts
        setze_kamera(
            ort_m=(-0.38, -0.78, 0.32),
            ziel_m=(-0.30, 0.03, 0.045),
            brennweite_mm=46.0,
            blende=4.0,
            fokus_punkt_m=(-0.30, -0.04, 0.032),
        )

    elif szene == "kueche-hochformat":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.location = (-0.44, 0.03, 0.0)
        root.rotation_euler = (0.0, 0.0, math.radians(-18.0))

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location
        erstelle_schuessel_mit_mehl(
            tuple(p_welt), mit_mehl=True, skalierung=0.86, farbe_srgb=(0.18, 0.175, 0.17), flaches_mehl=True
        )

        # Naeher an der Waage im Hochformat, Mehl klar sichtbar, darueber ruhige moderne Kueche mit Oberschrank & LED!
        setze_kamera(
            ort_m=(-0.60, -0.64, 0.33),
            ziel_m=(-0.41, 0.06, 0.16),
            brennweite_mm=38.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-breit-16x9":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.location = (-0.22, 0.02, 0.0)
        root.rotation_euler = (0.0, 0.0, math.radians(16.0))

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location

        # Waage deutlich groesser rechts im Bild, links ruhige freie Kuechenflaeche fuer Text
        setze_kamera(
            ort_m=(0.02, -0.60, 0.24),
            ziel_m=(-0.38, 0.04, 0.075),
            brennweite_mm=46.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    else:
        raise ValueError(f"Unbekannte Szene: {szene}")


def main() -> None:
    t0 = time.perf_counter()
    args = parse_args()
    breite, hoehe = (int(x) for x in args.aufloesung.lower().split("x"))

    szene_leeren()
    # Physikalisch kalibrierte Belichtung fuer akkurate sRGB-Werte (#3a3a3e, #161618, RAL 9003)
    if args.szene.startswith("kueche-"):
        exposure = -0.25
    elif args.schema == "weiss":
        exposure = -0.18
    else:
        exposure = -0.32
    konfiguriere_cycles(breite, hoehe, args.samples, exposure=exposure)
    if args.szene.startswith("kueche-"):
        konfiguriere_objektiv_optik(verzeichnung=-0.0035, dispersion=0.0014)
    elif args.szene != "explosion":
        konfiguriere_objektiv_optik(verzeichnung=-0.0012, dispersion=0.0006)
    richte_szene_ein(args)

    ausgabe = pathlib.Path(args.ausgabe)
    if not ausgabe.is_absolute():
        ausgabe = (REPO / ausgabe).resolve()
    ausgabe.parent.mkdir(parents=True, exist_ok=True)
    bpy.context.scene.render.filepath = str(ausgabe)

    bpy.ops.render.render(write_still=True)
    dauer = time.perf_counter() - t0
    print(f"FERTIG {args.szene} ({args.schema}, {breite}x{hoehe}, {args.samples} spp) in {dauer:.1f}s -> {ausgabe}")


if __name__ == "__main__":
    main()

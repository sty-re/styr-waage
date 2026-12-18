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
from mathutils import Euler, Matrix, Vector

REPO = pathlib.Path(__file__).resolve().parent.parent
RENDERINGS_DIR = pathlib.Path(__file__).resolve().parent
BUILD_DIR = RENDERINGS_DIR / "build"
ASSETS_DIR = RENDERINGS_DIR / "assets"
FIRMWARE_BILDER = REPO / "firmware" / "bilder"

MM = 0.001

# Teile, die im zusammengebauten Zustand aussen oder durch Oeffnungen sichtbar sind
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
    "fuesse",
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
    scene.cycles.filter_width = 1.15

    # GPU (OptiX, Rueckfall CUDA/CPU)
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


def konfiguriere_objektiv_optik(verzeichnung: float = -0.0035, dispersion: float = 0.0016) -> None:
    """Subtile physikalische Objektiv-Optik im Blender 5.2 Compositor (kein kuenstliches Gluehen)."""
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
            winkel = edge.calc_face_angle(0.0)
            edge.smooth = winkel < grenze
        else:
            edge.smooth = False
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    return mesh


# ---------------------------------------------------------------------------
# Materialien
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
    schicht_staerke: float = 0.62,
    rauheit: float = 0.44,
    bevel_mm: float = 0.22,
) -> bpy.types.Material:
    """Realistisches 3D-gedrucktes PETG:
    - 0,12-mm-Schichtlinien (rundes Extrusionsprofil, 1D-Z-Varianz, Rauheitskontrast) an Seitenwaenden & Fasen
    - Kraeftige pulverbeschichtete Textured-PEI-Druckbettstruktur (Voronoi Smooth F1 + organisches Noise + Mikro-Glanz)
      auf den Sichtflaechen, die beim Druck auf dem Bett liegen (dot(N, druck_achse) < -0.95).
    """
    mat, nt, bsdf, _ = _neues_material(name)
    col = rgb_linear(srgb)
    helligkeit = (srgb[0] + srgb[1] + srgb[2]) / 3.0
    bsdf.inputs["Base Color"].default_value = col
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["IOR"].default_value = 1.52
    bsdf.inputs["Specular IOR Level"].default_value = 0.46 if helligkeit < 0.18 else 0.50
    bsdf.inputs["Coat Weight"].default_value = 0.08
    bsdf.inputs["Coat Roughness"].default_value = 0.20

    # Bevel-Normale fuer feine Glanzlichter an harten CAD-Kanten
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = bevel_mm * MM
    bevel.location = (-360, -260)

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    texcoord.location = (-1500, 0)

    # Kraeftige pulverbeschichtete Textured-PEI-Struktur (Voronoi Smooth F1 + leicht verzogenes Noise, ~0,35 mm Korn)
    noise_warp = nt.nodes.new("ShaderNodeTexNoise")
    noise_warp.inputs["Scale"].default_value = 1650.0
    noise_warp.inputs["Detail"].default_value = 4.0
    noise_warp.inputs["Roughness"].default_value = 0.55
    noise_warp.location = (-1260, 140)
    nt.links.new(texcoord.outputs["Object"], noise_warp.inputs["Vector"])

    # Leichte organische Verzerrung der Objektkoordinaten fuer typische PEI-Pulver-Ruecken
    warp_scale = nt.nodes.new("ShaderNodeVectorMath")
    warp_scale.operation = "SCALE"
    warp_scale.inputs["Scale"].default_value = 0.00028
    warp_scale.location = (-1040, 140)
    nt.links.new(noise_warp.outputs["Color"], warp_scale.inputs[0])

    warp_add = nt.nodes.new("ShaderNodeVectorMath")
    warp_add.operation = "ADD"
    warp_add.location = (-860, 100)
    nt.links.new(texcoord.outputs["Object"], warp_add.inputs[0])
    nt.links.new(warp_scale.outputs["Vector"], warp_add.inputs[1])

    vor_pei = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_pei.feature = "SMOOTH_F1"
    vor_pei.inputs["Scale"].default_value = 2650.0
    vor_pei.inputs["Smoothness"].default_value = 0.24
    vor_pei.inputs["Randomness"].default_value = 0.94
    vor_pei.location = (-660, 160)
    nt.links.new(warp_add.outputs["Vector"], vor_pei.inputs["Vector"])

    # Zweite feinere PEI-Pulverebene fuer realistische Makro-Detaildichte
    vor_pei_fine = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_pei_fine.feature = "F1"
    vor_pei_fine.inputs["Scale"].default_value = 5800.0
    vor_pei_fine.inputs["Randomness"].default_value = 0.90
    vor_pei_fine.location = (-660, -60)
    nt.links.new(warp_add.outputs["Vector"], vor_pei_fine.inputs["Vector"])

    # Kombinierte PEI-Hoehe: 0.72 * Smooth_F1 + 0.28 * Fine_F1
    mix_pei = nt.nodes.new("ShaderNodeMath")
    mix_pei.operation = "MULTIPLY_ADD"
    mix_pei.inputs[1].default_value = 0.35
    mix_pei.location = (-440, 80)
    nt.links.new(vor_pei_fine.outputs["Distance"], mix_pei.inputs[0])
    nt.links.new(vor_pei.outputs["Distance"], mix_pei.inputs[2])

    # Basis-Rauheitsvariation
    noise_r = nt.nodes.new("ShaderNodeTexNoise")
    noise_r.inputs["Scale"].default_value = 1600.0
    noise_r.inputs["Detail"].default_value = 5.0
    noise_r.inputs["Roughness"].default_value = 0.60
    noise_r.location = (-860, 340)
    nt.links.new(texcoord.outputs["Object"], noise_r.inputs["Vector"])

    if druck_achse is not None:
        # 1. Hoehe h entlang der realen Druckachse (exakt 0,12 mm Schichthoehe!)
        dot_pos = nt.nodes.new("ShaderNodeVectorMath")
        dot_pos.operation = "DOT_PRODUCT"
        dot_pos.inputs[1].default_value = tuple(druck_achse)
        dot_pos.location = (-1160, -240)
        nt.links.new(texcoord.outputs["Object"], dot_pos.inputs[0])

        mul_freq = nt.nodes.new("ShaderNodeMath")
        mul_freq.operation = "MULTIPLY"
        mul_freq.inputs[1].default_value = math.pi / 0.00012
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
        pow_bead.inputs[1].default_value = 0.55
        pow_bead.location = (-440, -240)
        nt.links.new(abs_sin.outputs["Value"], pow_bead.inputs[0])

        # 2. Subtile Schicht-zu-Schicht-Extrusionsvarianz (1D-Noise entlang Druckhoehe h)
        noise_z = nt.nodes.new("ShaderNodeTexNoise")
        noise_z.noise_dimensions = "1D"
        noise_z.inputs["Scale"].default_value = 2600.0
        noise_z.inputs["Detail"].default_value = 2.0
        noise_z.inputs["Roughness"].default_value = 0.5
        noise_z.location = (-960, -420)
        nt.links.new(dot_pos.outputs["Value"], noise_z.inputs["W"])

        mod_z = nt.nodes.new("ShaderNodeMapRange")
        mod_z.inputs["From Min"].default_value = 0.22
        mod_z.inputs["From Max"].default_value = 0.78
        mod_z.inputs["To Min"].default_value = 0.72
        mod_z.inputs["To Max"].default_value = 1.25
        mod_z.location = (-660, -420)
        nt.links.new(noise_z.outputs["Fac"], mod_z.inputs["Value"])

        noise_z_slow = nt.nodes.new("ShaderNodeTexNoise")
        noise_z_slow.noise_dimensions = "1D"
        noise_z_slow.inputs["Scale"].default_value = 320.0
        noise_z_slow.inputs["Detail"].default_value = 2.0
        noise_z_slow.location = (-960, -580)
        nt.links.new(dot_pos.outputs["Value"], noise_z_slow.inputs["W"])

        # 3. Orientierungsmasken:
        #    - Seitenwaende & 45°-Fasen (|dot| < 0.86) -> 0,12-mm-Schichtlinien
        #    - Druckbett-Seite (dot < -0.95) -> kraeftige Textured-PEI-Plattenstruktur!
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
        mask_seite.inputs["From Min"].default_value = 0.84
        mask_seite.inputs["From Max"].default_value = 0.97
        mask_seite.inputs["To Min"].default_value = 1.0
        mask_seite.inputs["To Max"].default_value = 0.0
        mask_seite.location = (-580, -720)
        nt.links.new(abs_n.outputs["Value"], mask_seite.inputs["Value"])

        # Nur echte Druckbettflaeche (dot_n nahe -1.0) bekommt volle Textured-PEI-Struktur
        mask_pei = nt.nodes.new("ShaderNodeMapRange")
        mask_pei.clamp = True
        mask_pei.inputs["From Min"].default_value = -0.96
        mask_pei.inputs["From Max"].default_value = -0.82
        mask_pei.inputs["To Min"].default_value = 1.0
        mask_pei.inputs["To Max"].default_value = 0.0
        mask_pei.location = (-580, -900)
        nt.links.new(dot_n.outputs["Value"], mask_pei.inputs["Value"])

        # Kombiniertes Schicht-Hoehenfeld (0,12 mm Profil * Z-Varianz * Seitenmaske)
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

        # Rauheit Seitenwand: Schichtruecken minimal glaenzender, Rille matter + Z-Band-Schimmer
        inv_bead = nt.nodes.new("ShaderNodeMapRange")
        inv_bead.clamp = True
        inv_bead.inputs["From Min"].default_value = 0.0
        inv_bead.inputs["From Max"].default_value = 1.0
        inv_bead.inputs["To Min"].default_value = min(0.68, rauheit + 0.09)
        inv_bead.inputs["To Max"].default_value = max(0.26, rauheit - 0.07)
        inv_bead.location = (-260, 260)
        nt.links.new(pow_bead.outputs["Value"], inv_bead.inputs["Value"])

        z_rough_shift = nt.nodes.new("ShaderNodeMapRange")
        z_rough_shift.inputs["From Min"].default_value = 0.25
        z_rough_shift.inputs["From Max"].default_value = 0.75
        z_rough_shift.inputs["To Min"].default_value = -0.045
        z_rough_shift.inputs["To Max"].default_value = 0.045
        z_rough_shift.location = (-260, 440)
        nt.links.new(noise_z_slow.outputs["Fac"], z_rough_shift.inputs["Value"])

        rough_seite = nt.nodes.new("ShaderNodeMath")
        rough_seite.operation = "ADD"
        rough_seite.use_clamp = True
        rough_seite.location = (-60, 320)
        nt.links.new(inv_bead.outputs["Result"], rough_seite.inputs[0])
        nt.links.new(z_rough_shift.outputs["Result"], rough_seite.inputs[1])

        # Rauheit Textured-PEI: feine glatte PEI-Mikrofacetten (0.24..0.38 -> echter PETG-PEI-Schimmer!)
        rough_pei = nt.nodes.new("ShaderNodeMapRange")
        rough_pei.clamp = True
        rough_pei.inputs["From Min"].default_value = 0.10
        rough_pei.inputs["From Max"].default_value = 0.90
        rough_pei.inputs["To Min"].default_value = 0.23
        rough_pei.inputs["To Max"].default_value = 0.40
        rough_pei.location = (-260, 80)
        nt.links.new(mix_pei.outputs["Value"], rough_pei.inputs["Value"])

        mix_rough = nt.nodes.new("ShaderNodeMix")
        mix_rough.data_type = "FLOAT"
        mix_rough.location = (110, 220)
        nt.links.new(mask_pei.outputs["Result"], mix_rough.inputs["Factor"])
        nt.links.new(rough_seite.outputs["Value"], mix_rough.inputs["A"])
        nt.links.new(rough_pei.outputs["Result"], mix_rough.inputs["B"])
        nt.links.new(mix_rough.outputs["Result"], bsdf.inputs["Roughness"])

        # Bump 1: 0,12-mm-Schichtlinien auf Bevel-Normale
        bump_layer = nt.nodes.new("ShaderNodeBump")
        bump_layer.inputs["Strength"].default_value = schicht_staerke
        bump_layer.inputs["Distance"].default_value = 0.000038
        bump_layer.location = (40, -240)
        nt.links.new(mul_s2.outputs["Value"], bump_layer.inputs["Height"])
        nt.links.new(bevel.outputs["Normal"], bump_layer.inputs["Normal"])

        # Bump 2: Kraeftige Textured-PEI-Plattenstruktur auf den Druckbett-Flaechen
        mul_pei_m = nt.nodes.new("ShaderNodeMath")
        mul_pei_m.operation = "MULTIPLY"
        mul_pei_m.location = (-200, 20)
        nt.links.new(mix_pei.outputs["Value"], mul_pei_m.inputs[0])
        nt.links.new(mask_pei.outputs["Result"], mul_pei_m.inputs[1])

        bump_pei = nt.nodes.new("ShaderNodeBump")
        bump_pei.inputs["Strength"].default_value = 0.85
        bump_pei.inputs["Distance"].default_value = 0.000095
        bump_pei.location = (180, -240)
        nt.links.new(mul_pei_m.outputs["Value"], bump_pei.inputs["Height"])
        nt.links.new(bump_layer.outputs["Normal"], bump_pei.inputs["Normal"])
        nt.links.new(bump_pei.outputs["Normal"], bsdf.inputs["Normal"])
    else:
        map_r = nt.nodes.new("ShaderNodeMapRange")
        map_r.inputs["From Min"].default_value = 0.25
        map_r.inputs["From Max"].default_value = 0.75
        map_r.inputs["To Min"].default_value = max(0.30, rauheit - 0.04)
        map_r.inputs["To Max"].default_value = min(0.68, rauheit + 0.05)
        nt.links.new(noise_r.outputs["Fac"], map_r.inputs["Value"])
        nt.links.new(map_r.outputs["Result"], bsdf.inputs["Roughness"])

        bump_pei = nt.nodes.new("ShaderNodeBump")
        bump_pei.inputs["Strength"].default_value = 0.08
        bump_pei.inputs["Distance"].default_value = 0.000008
        nt.links.new(mix_pei.outputs["Value"], bump_pei.inputs["Height"])
        nt.links.new(bevel.outputs["Normal"], bump_pei.inputs["Normal"])
        nt.links.new(bump_pei.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def mat_display_glas(name: str = "mat_display_glas") -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = (0.004, 0.004, 0.005, 1.0)
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Roughness"].default_value = 0.018
    bsdf.inputs["IOR"].default_value = 1.52
    bsdf.inputs["Specular IOR Level"].default_value = 0.58
    bsdf.inputs["Coat Weight"].default_value = 1.0
    bsdf.inputs["Coat Roughness"].default_value = 0.012
    bsdf.inputs["Coat IOR"].default_value = 1.52
    return mat


def mat_display_aktiv(
    bild_pfad: pathlib.Path,
    emission_staerke: float = 1.55,
    name: str = "mat_display_aktiv",
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    # Schwarzer Glas-Untergrund mit echter Spiegelung
    bsdf.inputs["Base Color"].default_value = (0.0025, 0.0027, 0.0032, 1.0)
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Roughness"].default_value = 0.018
    bsdf.inputs["IOR"].default_value = 1.52
    bsdf.inputs["Specular IOR Level"].default_value = 0.58
    bsdf.inputs["Coat Weight"].default_value = 1.0
    bsdf.inputs["Coat Roughness"].default_value = 0.012
    bsdf.inputs["Coat IOR"].default_value = 1.52

    img = bpy.data.images.load(str(bild_pfad), check_existing=True)
    img.colorspace_settings.name = "sRGB"

    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.extension = "CLIP"
    tex.interpolation = "Cubic"
    tex.location = (-520, 60)

    # Dezenter IPS-Schwarzwert-Sockel (800:1 Kontrast -> sehr geringes Restlicht im Schwarz)
    add_ips = nt.nodes.new("ShaderNodeMix")
    add_ips.data_type = "RGBA"
    add_ips.blend_type = "ADD"
    add_ips.inputs["Factor"].default_value = 1.0
    add_ips.inputs["B"].default_value = (0.0018, 0.0021, 0.0026, 1.0)
    add_ips.location = (-160, 60)
    nt.links.new(tex.outputs["Color"], add_ips.inputs["A"])

    nt.links.new(add_ips.outputs["Result"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = emission_staerke
    return mat


def mat_metall(
    name: str,
    srgb: list[float],
    rauheit: float = 0.25,
    bevel_mm: float = 0.22,
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Metallic"].default_value = 0.96
    bsdf.inputs["Roughness"].default_value = rauheit

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    texcoord.location = (-800, 0)
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 600.0
    noise.inputs["Detail"].default_value = 5.0
    noise.location = (-520, 80)
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])

    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = max(0.10, rauheit - 0.05)
    mr.inputs["To Max"].default_value = min(0.55, rauheit + 0.06)
    mr.location = (-260, 80)
    nt.links.new(noise.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])

    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = bevel_mm * MM
    bevel.location = (-260, -180)
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_gummi(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = 0.56
    bsdf.inputs["Specular IOR Level"].default_value = 0.35
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.35 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_platine(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = 0.26
    bsdf.inputs["Coat Weight"].default_value = 0.40
    bsdf.inputs["Coat Roughness"].default_value = 0.16
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.15 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_akku(name: str, srgb: list[float]) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Metallic"].default_value = 0.72
    bsdf.inputs["Roughness"].default_value = 0.30
    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 60.0
    noise.inputs["Detail"].default_value = 4.0
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.35 * MM
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.00015
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bevel.outputs["Normal"], bump.inputs["Normal"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_kabel(name: str, srgb: list[float], teil_name: str = "") -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    if teil_name == "displaykabel":
        # Echtes Kapton-Polyimid-Flexkabel (sattes dunkles Bernstein-Kupfer)
        bsdf.inputs["Base Color"].default_value = rgb_linear((0.56, 0.28, 0.055))
        bsdf.inputs["Metallic"].default_value = 0.28
        bsdf.inputs["Roughness"].default_value = 0.22
        bsdf.inputs["Coat Weight"].default_value = 0.45
        bsdf.inputs["Coat Roughness"].default_value = 0.14
    elif teil_name == "kabel_zelle":
        # Geschirmtes PVC-Kabel der Wiegezelle (matt-schwarz, wie CZL601 / Zemic L6D)
        bsdf.inputs["Base Color"].default_value = rgb_linear((0.055, 0.055, 0.060))
        bsdf.inputs["Metallic"].default_value = 0.0
        bsdf.inputs["Roughness"].default_value = 0.56
        bsdf.inputs["Specular IOR Level"].default_value = 0.25
    else:
        # LiPo-Anschlusskabel (matt-dunkelgrau/schwarz)
        bsdf.inputs["Base Color"].default_value = rgb_linear((0.075, 0.075, 0.080))
        bsdf.inputs["Metallic"].default_value = 0.0
        bsdf.inputs["Roughness"].default_value = 0.54
        bsdf.inputs["Specular IOR Level"].default_value = 0.26
    return mat


def material_fuer_teil(
    teil_name: str,
    info: dict,
    schema: str,
    prefix: str,
) -> bpy.types.Material:
    rolle = info["rolle"]
    srgb = info["farben"][schema]
    mat_name = f"{prefix}_{teil_name}_{schema}"

    if info["gruppe"] == "druck":
        # Realistisches 0,12-mm-PETG-Finish (Front/Knopf, Weiss, Graphit)
        if rolle in ("front", "knopf") and srgb[0] < 0.15:
            return mat_petg(mat_name, srgb, info["druck_achse"], schicht_staerke=0.66, rauheit=0.44, bevel_mm=0.18)
        if schema == "weiss" and rolle in ("koerper", "platte"):
            return mat_petg(mat_name, srgb, info["druck_achse"], schicht_staerke=0.58, rauheit=0.41, bevel_mm=0.22)
        return mat_petg(mat_name, srgb, info["druck_achse"], schicht_staerke=0.65, rauheit=0.45, bevel_mm=0.22)

    if teil_name == "display":
        return mat_display_glas(mat_name)
    if rolle == "gummi":
        return mat_gummi(mat_name, srgb)
    if rolle == "alu":
        return mat_metall(mat_name, srgb, rauheit=0.28, bevel_mm=0.25)
    if rolle == "stahl":
        return mat_metall(mat_name, srgb, rauheit=0.22, bevel_mm=0.18)
    if rolle == "platine":
        return mat_platine(mat_name, srgb)
    if rolle == "akku":
        return mat_akku(mat_name, srgb)
    if rolle == "kabel":
        return mat_kabel(mat_name, srgb, teil_name=teil_name)
    # bauteile, loetseite, stecker
    return mat_petg(mat_name, srgb, None, schicht_staerke=0.0, rauheit=0.44, bevel_mm=0.15)


# ---------------------------------------------------------------------------
# Waage laden
# ---------------------------------------------------------------------------

def erstelle_display_aktiv_objekt(
    meta: dict,
    bild_pfad: pathlib.Path,
    emission_staerke: float,
    name: str,
) -> bpy.types.Object:
    d = meta["display"]
    norm = Vector(d["normale_aussen"]).normalized()
    # 0.04 mm vor dem Deckglas-Quader, damit kein Z-Fighting entsteht, aber sauber hinter dem 1.2 mm Rand
    offset = norm * (0.04 * MM)
    ecken = [Vector(p) * MM + offset for p in d["aktiv_ecken"]]

    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(v) for v in ecken], [], [(0, 1, 2, 3)])
    uv_layer = mesh.uv_layers.new(name="UVMap")
    uvs = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    for loop_idx, uv in enumerate(uvs):
        uv_layer.data[loop_idx].uv = uv
    mesh.update()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat_display_aktiv(bild_pfad, emission_staerke, name=f"mat_{name}"))
    return obj


def lade_waage(
    variante: str,
    schema: str,
    bildschirm_pfad: pathlib.Path,
    alle_teile: bool = False,
    emission_staerke: float = 1.55,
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
        objekte[teil_name] = obj

    if "display" in objekte:
        aktiv = erstelle_display_aktiv_objekt(meta, bildschirm_pfad, emission_staerke, f"{prefix}_display_aktiv")
        aktiv.parent = root
        objekte["display_aktiv"] = aktiv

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
) -> bpy.types.Object:
    cam_data = bpy.data.cameras.new("Kamera")
    cam_data.lens = brennweite_mm
    cam_data.sensor_fit = "AUTO"
    cam_data.sensor_width = 36.0
    cam_data.sensor_height = 24.0
    cam_data.clip_start = 0.01
    cam_data.clip_end = 50.0
    cam_data.shift_x = shift_x
    cam_data.shift_y = shift_y

    cam = bpy.data.objects.new("Kamera", cam_data)
    bpy.context.collection.objects.link(cam)
    cam.location = Vector(ort_m)

    richtung = Vector(ziel_m) - Vector(ort_m)
    rot_quat = richtung.to_track_quat("-Z", "Y")
    cam.rotation_euler = rot_quat.to_euler()

    if blende is not None:
        cam_data.dof.use_dof = True
        if fokus_punkt_m is not None:
            cam_data.dof.focus_distance = (Vector(fokus_punkt_m) - Vector(ort_m)).length
        else:
            cam_data.dof.focus_distance = richtung.length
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
    spread_deg: float = 110.0,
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


def welt_hdri(hdri_datei: str, staerke: float = 0.4, rotation_z_deg: float = 0.0, hintergrund_rgb=None) -> None:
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
        tc.location = (-560, 120)
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(rotation_z_deg))
        mp.location = (-360, 120)
        env = nt.nodes.new("ShaderNodeTexEnvironment")
        env.image = bpy.data.images.load(str(hdri_pfad), check_existing=True)
        env.location = (-120, 120)
        nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], env.inputs["Vector"])
        nt.links.new(env.outputs["Color"], bg_env.inputs["Color"])
    else:
        bg_env.inputs["Color"].default_value = (0.8, 0.8, 0.82, 1.0)

    if hintergrund_rgb is not None:
        lp = nt.nodes.new("ShaderNodeLightPath")
        lp.location = (180, 320)
        bg_cam = nt.nodes.new("ShaderNodeBackground")
        bg_cam.inputs["Color"].default_value = rgb_linear(hintergrund_rgb)
        bg_cam.inputs["Strength"].default_value = 1.0
        bg_cam.location = (180, -80)
        mix = nt.nodes.new("ShaderNodeMixShader")
        mix.location = (400, 80)
        nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
        nt.links.new(bg_env.outputs["Background"], mix.inputs[1])
        nt.links.new(bg_cam.outputs["Background"], mix.inputs[2])
        nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
    else:
        nt.links.new(bg_env.outputs["Background"], out.inputs["Surface"])


# ---------------------------------------------------------------------------
# Studio-Umgebung (nahtlose Hohlkehle, ruhiges Licht)
# ---------------------------------------------------------------------------

def _erstelle_hohlkehle(name: str, mat: bpy.types.Material, boden_z: float = 0.0, rot_z_deg: float = 0.0) -> bpy.types.Object:
    """Echte nahtlose Studio-Hohlkehle (Boden -> großer Radius -> Rueckwand), ohne Horizontkante."""
    bm = bmesh.new()
    breite = 6.0
    x0, x1 = -breite / 2.0, breite / 2.0

    # Profil in (y, z): vorn bei y = -3.0, Kurve ab y = 0.85 mit Radius 1.25 m bis Wand bei y = 2.10, z = 3.6
    r = 1.25
    y_start = 0.85
    profil: list[tuple[float, float]] = [(-3.2, boden_z), (y_start, boden_z)]
    n_kurve = 36
    for i in range(1, n_kurve + 1):
        a = (math.pi / 2.0) * (i / n_kurve)
        y = y_start + r * math.sin(a)
        z = boden_z + r * (1.0 - math.cos(a))
        profil.append((y, z))
    profil.append((y_start + r, boden_z + r + 2.8))

    streifen = []
    for y, z in profil:
        v0 = bm.verts.new((x0, y, z))
        v1 = bm.verts.new((x1, y, z))
        streifen.append((v0, v1))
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
    # Neutrales ruhiges Studio-Grau: bei weisser Waage minimal abgesetzt fuer klare Kanten
    if fuer_explosion:
        srgb_grund = [0.85, 0.855, 0.865]
    elif schema == "weiss":
        srgb_grund = [0.78, 0.785, 0.795]
    else:
        srgb_grund = [0.88, 0.885, 0.895]

    mat, _, bsdf, _ = _neues_material("mat_studio_hohlkehle")
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb_grund)
    bsdf.inputs["Roughness"].default_value = 0.94
    bsdf.inputs["Specular IOR Level"].default_value = 0.04
    _erstelle_hohlkehle("StudioHohlkehle", mat, boden_z=boden_z, rot_z_deg=hohlkehle_rot_z)

    # Studio-HDRI mit Rotation weg vom direkten Display-Spiegelwinkel
    welt_hdri("studio_small_09_2k.hdr", staerke=0.26, rotation_z_deg=115.0, hintergrund_rgb=srgb_grund)

    # Hauptlicht links-vorn-tief (ausserhalb des Display-Spiegelwinkels!)
    flaechenlicht(
        "StudioKey",
        ort_m=(-0.95, -0.88, 0.56),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=24.0 if schema == "graphit" else 19.0,
        groesse_x=0.80,
        groesse_y=0.55,
        farbe=(1.0, 0.992, 0.98),
        spread_deg=85.0,
    )
    # Fuelllicht weich von rechts-vorn
    flaechenlicht(
        "StudioFill",
        ort_m=(0.95, -0.62, 0.50),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=11.0 if schema == "graphit" else 9.0,
        groesse_x=0.90,
        groesse_y=0.60,
        farbe=(0.965, 0.985, 1.0),
        spread_deg=115.0,
    )
    # Kantenlicht von hinten-oben (zeichnet Fasen und Plattenspalt sauber nach)
    flaechenlicht(
        "StudioRim",
        ort_m=(0.15, 0.92, 0.62),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=16.0 if schema == "graphit" else 12.0,
        groesse_x=0.95,
        groesse_y=0.25,
        farbe=(1.0, 1.0, 1.0),
        spread_deg=75.0,
    )
    # Weiche Decken-Aufhellung fuer gleichmaessige Hohlkehle (weiter hinten, damit nichts im Display spiegelt)
    flaechenlicht(
        "StudioTop",
        ort_m=(0.0, 0.72, 1.38),
        ziel_m=(0.0, 0.45, 0.0),
        leistung_w=19.0 if schema == "graphit" else 15.0,
        groesse_x=1.6,
        groesse_y=1.1,
        farbe=(1.0, 1.0, 1.0),
        spread_deg=115.0,
    )


# ---------------------------------------------------------------------------
# PBR-Textur-Materialien (CC0 Poly Haven) fuer Kueche & Requisiten
# ---------------------------------------------------------------------------

def mat_pbr_polyhaven(
    name: str,
    stamm: str,
    scale: tuple[float, float, float] = (1.0, 1.0, 1.0),
    rot_deg: tuple[float, float, float] = (0.0, 0.0, 0.0),
    rot_z_deg: float = 0.0,
    normal_staerke: float = 0.45,
    rough_mult: float = 1.0,
    color_gain: float = 1.0,
    color_sat: float = 1.0,
    coat: float = 0.0,
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = 0.25

    tc = nt.nodes.new("ShaderNodeTexCoord")
    tc.location = (-1000, 0)
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = scale
    rx, ry, rz = rot_deg
    mp.inputs["Rotation"].default_value = (
        math.radians(rx),
        math.radians(ry),
        math.radians(rz + rot_z_deg),
    )
    mp.location = (-780, 0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])

    diff_p = ASSETS_DIR / f"{stamm}_diff_2k.jpg"
    rough_p = ASSETS_DIR / f"{stamm}_rough_2k.jpg"
    nor_p = ASSETS_DIR / f"{stamm}_nor_gl_2k.jpg"

    if diff_p.is_file():
        tex_d = nt.nodes.new("ShaderNodeTexImage")
        tex_d.image = bpy.data.images.load(str(diff_p), check_existing=True)
        tex_d.image.colorspace_settings.name = "sRGB"
        tex_d.projection = "BOX"
        tex_d.projection_blend = 0.15
        tex_d.location = (-480, 240)
        nt.links.new(mp.outputs["Vector"], tex_d.inputs["Vector"])

        hsv = nt.nodes.new("ShaderNodeHueSaturation")
        hsv.inputs["Saturation"].default_value = color_sat
        hsv.inputs["Value"].default_value = color_gain
        hsv.location = (-160, 240)
        nt.links.new(tex_d.outputs["Color"], hsv.inputs["Color"])
        nt.links.new(hsv.outputs["Color"], bsdf.inputs["Base Color"])

    if rough_p.is_file():
        tex_r = nt.nodes.new("ShaderNodeTexImage")
        tex_r.image = bpy.data.images.load(str(rough_p), check_existing=True)
        tex_r.image.colorspace_settings.name = "Non-Color"
        tex_r.projection = "BOX"
        tex_r.projection_blend = 0.15
        tex_r.location = (-480, -20)
        nt.links.new(mp.outputs["Vector"], tex_r.inputs["Vector"])

        mul = nt.nodes.new("ShaderNodeMath")
        mul.operation = "MULTIPLY"
        mul.use_clamp = True
        mul.inputs[1].default_value = rough_mult
        mul.location = (-160, -20)
        nt.links.new(tex_r.outputs["Color"], mul.inputs[0])
        nt.links.new(mul.outputs["Value"], bsdf.inputs["Roughness"])

    if nor_p.is_file():
        tex_n = nt.nodes.new("ShaderNodeTexImage")
        tex_n.image = bpy.data.images.load(str(nor_p), check_existing=True)
        tex_n.image.colorspace_settings.name = "Non-Color"
        tex_n.projection = "BOX"
        tex_n.projection_blend = 0.15
        tex_n.location = (-480, -280)
        nt.links.new(mp.outputs["Vector"], tex_n.inputs["Vector"])

        nmap = nt.nodes.new("ShaderNodeNormalMap")
        nmap.inputs["Strength"].default_value = normal_staerke
        nmap.location = (-160, -280)
        nt.links.new(tex_n.outputs["Color"], nmap.inputs["Color"])
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def mat_keramik(name: str, srgb: tuple[float, float, float], rauheit: float = 0.24) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear(srgb)
    bsdf.inputs["Roughness"].default_value = rauheit
    bsdf.inputs["Specular IOR Level"].default_value = 0.52
    bsdf.inputs["Coat Weight"].default_value = 0.28
    bsdf.inputs["Coat Roughness"].default_value = 0.14

    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 160.0
    noise.inputs["Detail"].default_value = 4.0
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])

    # Feine Drehspuren (horizontal um Z)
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
    mix.inputs[1].default_value = 0.25
    nt.links.new(sin.outputs["Value"], mix.inputs[0])
    nt.links.new(noise.outputs["Fac"], mix.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.00025
    nt.links.new(mix.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_mehl(name: str = "mat_mehl") -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear((0.945, 0.925, 0.875))
    bsdf.inputs["Roughness"].default_value = 0.96
    bsdf.inputs["Specular IOR Level"].default_value = 0.15
    bsdf.inputs["Subsurface Weight"].default_value = 0.22
    bsdf.inputs["Subsurface Scale"].default_value = 0.004

    tc = nt.nodes.new("ShaderNodeTexCoord")
    n1 = nt.nodes.new("ShaderNodeTexNoise")
    n1.inputs["Scale"].default_value = 85.0
    n1.inputs["Detail"].default_value = 8.0
    n1.inputs["Roughness"].default_value = 0.72
    nt.links.new(tc.outputs["Object"], n1.inputs["Vector"])

    n2 = nt.nodes.new("ShaderNodeTexNoise")
    n2.inputs["Scale"].default_value = 650.0
    n2.inputs["Detail"].default_value = 6.0
    nt.links.new(tc.outputs["Object"], n2.inputs["Vector"])

    add = nt.nodes.new("ShaderNodeMath")
    add.operation = "MULTIPLY_ADD"
    add.inputs[1].default_value = 0.35
    nt.links.new(n2.outputs["Fac"], add.inputs[0])
    nt.links.new(n1.outputs["Fac"], add.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.55
    bump.inputs["Distance"].default_value = 0.0012
    nt.links.new(add.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_glas_klar(name: str = "mat_glas_klar") -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = (0.98, 0.99, 0.985, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.03
    bsdf.inputs["IOR"].default_value = 1.50
    bsdf.inputs["Transmission Weight"].default_value = 0.96
    return mat


# ---------------------------------------------------------------------------
# Schlichte Kuechen-Requisiten (in Blender modelliert)
# ---------------------------------------------------------------------------

def _drehkoerper(name: str, profil_rz: list[tuple[float, float]], segmente: int = 96) -> bpy.types.Object:
    """Erzeugt einen geschlossenen oder offenen Rotationskoerper um Z."""
    bm = bmesh.new()
    ringe = []
    for r, z in profil_rz:
        if r <= 1e-6:
            v = bm.verts.new((0.0, 0.0, z))
            ringe.append([v])
        else:
            ring = []
            for i in range(segmente):
                a = 2.0 * math.pi * i / segmente
                ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z)))
            ringe.append(ring)

    for r0, r1 in zip(ringe, ringe[1:]):
        if len(r0) == 1 and len(r1) == segmente:
            c = r0[0]
            for i in range(segmente):
                bm.faces.new((c, r1[i], r1[(i + 1) % segmente]))
        elif len(r0) == segmente and len(r1) == 1:
            c = r1[0]
            for i in range(segmente):
                bm.faces.new((r0[i], c, r0[(i + 1) % segmente]))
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
    farbe_srgb: tuple[float, float, float] = (0.86, 0.84, 0.80),
    name_prefix: str = "Schuessel",
) -> bpy.types.Object:
    """Schlichte matte Keramikschuessel (Boden auf z=0 lokal), optional mit Mehlhaufen."""
    root = bpy.data.objects.new(name_prefix, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    # Profil in Metern (Durchmesser oben ~168 mm, unten ~102 mm, Hoehe ~78 mm)
    s = skalierung
    profil = [
        (0.000 * s, 0.000 * s),
        (0.048 * s, 0.000 * s),
        (0.052 * s, 0.004 * s),
        (0.062 * s, 0.015 * s),
        (0.074 * s, 0.036 * s),
        (0.081 * s, 0.058 * s),
        (0.084 * s, 0.076 * s),
        (0.083 * s, 0.079 * s),
        (0.080 * s, 0.079 * s),
        (0.078 * s, 0.075 * s),
        (0.074 * s, 0.056 * s),
        (0.066 * s, 0.034 * s),
        (0.053 * s, 0.016 * s),
        (0.042 * s, 0.009 * s),
        (0.000 * s, 0.008 * s),
    ]
    schuessel = _drehkoerper(f"{name_prefix}_Keramik", profil, segmente=96)
    schuessel.parent = root
    schuessel.data.materials.append(mat_keramik(f"mat_{name_prefix}", farbe_srgb, rauheit=0.26))

    if mit_mehl:
        # Organischer Mehlhaufen im Inneren der Schuessel (ca. 320 g Volumen)
        bm = bmesh.new()
        ringe_n = 28
        seg_n = 72
        r_max = 0.074 * s
        z_rand = 0.052 * s
        z_gipfel = 0.072 * s

        zentrum = bm.verts.new((0.0, 0.0, z_gipfel))
        ringe = []
        for ir in range(1, ringe_n + 1):
            t = ir / ringe_n
            r = r_max * t
            ring = []
            for j in range(seg_n):
                a = 2.0 * math.pi * j / seg_n
                # Sanfter natuerlicher Huegel mit glatter Kuppe ohne Pol-Knick
                basis = z_rand + (z_gipfel - z_rand) * (math.cos(t * math.pi * 0.5) ** 1.35)
                daempf = (t * t) * ((1.0 - t) ** 0.7)
                asym = (
                    0.011 * s * daempf * math.sin(a * 2.0 + 0.6)
                    + 0.007 * s * daempf * math.cos(a * 3.0 - 0.9)
                    + 0.004 * s * daempf * math.sin(a * 5.0 + t * 4.5)
                )
                z = basis + asym
                # Am Rand sanft nach unten zur Innenwand abfallen
                if t > 0.92:
                    z -= 0.006 * s * ((t - 0.92) / 0.08)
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
    breite: float = 0.25,
    tiefe: float = 0.175,
    dicke: float = 0.018,
    name: str = "Holzbrett",
) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(ort_m[0], ort_m[1], ort_m[2] + dicke / 2))
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (breite, tiefe, dicke)
    bpy.ops.object.transform_apply(scale=True)
    obj.rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))

    bev = obj.modifiers.new("Bevel", "BEVEL")
    bev.width = 0.0032
    bev.segments = 4
    bev.limit_method = "NONE"

    for p in obj.data.polygons:
        p.use_smooth = True

    mat = mat_pbr_polyhaven(
        f"mat_{name}",
        "kitchen_wood",
        scale=(2.2, 2.2, 2.2),
        rot_z_deg=90.0,
        normal_staerke=0.35,
        rough_mult=0.95,
        color_gain=0.90,
        color_sat=0.92,
    )
    obj.data.materials.append(mat)
    return obj


def erstelle_loeffel(
    ort_m: tuple[float, float, float],
    rot_z_deg: float = 0.0,
    name: str = "Holzloeffel",
) -> bpy.types.Object:
    """Schlichter Holzkuechenloeffel, flach auf z=0 liegend."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)
    root.rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))

    mat_holz = mat_pbr_polyhaven(
        f"mat_{name}",
        "oak_veneer_01",
        scale=(3.5, 3.5, 3.5),
        normal_staerke=0.25,
        rough_mult=0.92,
        color_gain=0.88,
        color_sat=0.90,
    )

    # Stiel: schlanker leicht verjuengter Holzstiel (120 mm lang, liegt sauber auf z=0)
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.0038, depth=0.118, location=(-0.022, 0.0, 0.0038))
    stiel = bpy.context.active_object
    stiel.name = f"{name}_Stiel"
    stiel.rotation_euler = (0.0, math.radians(90.0), 0.0)
    stiel.scale = (0.72, 1.0, 1.0)
    bpy.ops.object.transform_apply(rotation=True, scale=True)
    for p in stiel.data.polygons:
        p.use_smooth = True
    stiel.data.materials.append(mat_holz)
    stiel.parent = root

    # Laffe: sanfte ovale Mulde, weicher Uebergang zum Stiel
    bpy.ops.mesh.primitive_uv_sphere_add(segments=36, ring_count=20, radius=1.0, location=(0.056, 0.0, 0.0052))
    laffe = bpy.context.active_object
    laffe.name = f"{name}_Laffe"
    laffe.scale = (0.027, 0.017, 0.0052)
    bpy.ops.object.transform_apply(scale=True)
    for v in laffe.data.vertices:
        if v.co.z > 0.0052:
            r2 = (v.co.x - 0.056) ** 2 / (0.025 ** 2) + (v.co.y ** 2) / (0.015 ** 2)
            v.co.z = 0.0052 - 0.0020 * max(0.0, 1.0 - r2)
    laffe.data.update()
    for p in laffe.data.polygons:
        p.use_smooth = True
    laffe.data.materials.append(mat_holz)
    laffe.parent = root

    return root


def erstelle_vorratsglas(
    ort_m: tuple[float, float, float],
    hoehe: float = 0.145,
    radius: float = 0.048,
    fuellung: float = 0.68,
    name: str = "Vorratsglas",
) -> bpy.types.Object:
    """Schlichtes zylindrisches Vorratsglas mit Mehl und Holzdeckel fuer den Hintergrund."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    # Glaswand
    d = 0.0032
    profil_glas = [
        (0.0, 0.0),
        (radius - 0.004, 0.0),
        (radius, 0.004),
        (radius, hoehe - 0.012),
        (radius - 0.001, hoehe - 0.008),
        (radius - d, hoehe - 0.008),
        (radius - d, 0.006),
        (0.0, 0.006),
    ]
    glas = _drehkoerper(f"{name}_Glas", profil_glas, segmente=64)
    glas.parent = root
    glas.data.materials.append(mat_glas_klar())

    # Inhalt (Mehl)
    h_in = hoehe * fuellung
    profil_in = [
        (0.0, 0.0065),
        (radius - d - 0.0005, 0.0065),
        (radius - d - 0.0005, h_in),
        (0.0, h_in + 0.002),
    ]
    inhalt = _drehkoerper(f"{name}_Inhalt", profil_in, segmente=48)
    inhalt.parent = root
    inhalt.data.materials.append(mat_mehl(f"mat_{name}_inhalt"))

    # Holzdeckel
    profil_deckel = [
        (0.0, hoehe - 0.016),
        (radius - d - 0.001, hoehe - 0.016),
        (radius - d - 0.001, hoehe - 0.007),
        (radius + 0.001, hoehe - 0.007),
        (radius + 0.001, hoehe + 0.007),
        (radius - 0.002, hoehe + 0.010),
        (0.0, hoehe + 0.010),
    ]
    deckel = _drehkoerper(f"{name}_Deckel", profil_deckel, segmente=64)
    deckel.parent = root
    deckel.data.materials.append(
        mat_pbr_polyhaven(
            f"mat_{name}_deckel",
            "oak_veneer_01",
            scale=(2.8, 2.8, 2.8),
            normal_staerke=0.25,
            rough_mult=0.95,
            color_gain=0.88,
        )
    )
    return root


def _quader(
    name: str,
    x0: float,
    x1: float,
    y0: float,
    y1: float,
    z0: float,
    z1: float,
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


def _erstelle_pflanze(ort_m: tuple[float, float, float], skalierung: float = 1.0, name: str = "Kuechenpflanze") -> None:
    """Schlichte kleine Gruenpflanze im matten dunklen Keramiktopf fuer Regalnische und Ecke."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    s = skalierung
    profil_topf = [
        (0.0, 0.0),
        (0.036 * s, 0.0),
        (0.044 * s, 0.015 * s),
        (0.046 * s, 0.068 * s),
        (0.043 * s, 0.072 * s),
        (0.038 * s, 0.072 * s),
        (0.036 * s, 0.056 * s),
        (0.0, 0.056 * s),
    ]
    topf = _drehkoerper(f"{name}_Topf", profil_topf, segmente=48)
    topf.parent = root
    topf.data.materials.append(mat_keramik(f"mat_{name}_topf", (0.22, 0.21, 0.19), rauheit=0.58))

    mat_blatt = _mat_einfach(f"mat_{name}_blatt", (0.20, 0.29, 0.14), rauheit=0.52, coat=0.08, coat_rough=0.35)
    # 18 schlanke schraeg nach aussen gebogene Blaetter/Zweige
    for i in range(18):
        winkel = (2.0 * math.pi * i / 18.0) + (i % 3) * 0.22
        neig = math.radians(22.0 + (i % 4) * 14.0)
        laenge = (0.065 + (i % 3) * 0.022) * s
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=1.0)
        bl = bpy.context.active_object
        bl.name = f"{name}_Blatt_{i}"
        bl.scale = (0.008 * s, 0.003 * s, laenge * 0.5)
        bpy.ops.object.transform_apply(scale=True)
        bl.location = (
            math.cos(winkel) * 0.022 * s,
            math.sin(winkel) * 0.022 * s,
            0.062 * s + laenge * 0.36,
        )
        bl.rotation_euler = (neig * math.sin(winkel), -neig * math.cos(winkel), winkel)
        for p in bl.data.polygons:
            p.use_smooth = True
        bl.data.materials.append(mat_blatt)
        bl.parent = root


def _erstelle_stehendes_brett(ort_m: tuple[float, float, float], rot_z_deg: float = -6.0) -> None:
    """Aufrecht an die Eichen-Rueckwand gelehntes Holzschneidebrett mit Griff (wie im Referenzbild)."""
    mat = mat_pbr_polyhaven(
        "mat_stehbrett",
        "kitchen_wood",
        scale=(2.1, 2.1, 2.1),
        rot_z_deg=0.0,
        normal_staerke=0.32,
        rough_mult=0.92,
        color_gain=0.88,
        color_sat=0.94,
    )
    root = bpy.data.objects.new("Stehbrett", None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)
    root.rotation_euler = (math.radians(-8.5), 0.0, math.radians(rot_z_deg))

    b = _quader("Stehbrett_Platte", -0.095, 0.095, -0.009, 0.009, 0.0, 0.255, mat, bevel_w=0.004)
    b.parent = root
    g = _quader("Stehbrett_Griff", -0.020, 0.020, -0.008, 0.008, 0.248, 0.330, mat, bevel_w=0.004)
    g.parent = root


def _erstelle_keramik_flasche(ort_m: tuple[float, float, float], hoehe: float, radius: float, srgb, name: str) -> None:
    h, r = hoehe, radius
    profil = [
        (0.0, 0.0),
        (r * 0.92, 0.0),
        (r, h * 0.08),
        (r, h * 0.68),
        (r * 0.85, h * 0.78),
        (r * 0.34, h * 0.86),
        (r * 0.34, h * 0.98),
        (r * 0.26, h),
        (0.0, h),
    ]
    obj = _drehkoerper(name, profil, segmente=48)
    obj.location = Vector(ort_m)
    obj.data.materials.append(mat_keramik(f"mat_{name}", srgb, rauheit=0.45))


def baue_kuechenumgebung(fenster_links: bool = True) -> None:
    """Moderne L-Kueche nach Referenzfoto: warme Eichen-Arbeitsplatte und -Rueckwand,
    matt-anthrazitfarbene grifflose Schraenke, goldene LED-Unterbaubeleuchtung,
    Induktionskochfeld, Einbaubackofen mit beleuchteter Holznische, Spuele und Fenster links."""

    # Materialien der modernen Kueche (satte geölte Wildeiche + tiefmatte anthrazite Fronten wie Referenzfoto)
    mat_eiche_platte = mat_pbr_polyhaven(
        "mat_arbeitsplatte",
        "oak_veneer_01",
        scale=(1.25, 1.25, 1.25),
        rot_z_deg=90.0,
        normal_staerke=0.34,
        rough_mult=0.84,
        color_gain=0.72,
        color_sat=1.18,
        coat=0.10,
    )
    mat_eiche_wand = mat_pbr_polyhaven(
        "mat_nische_eiche",
        "oak_veneer_01",
        scale=(1.15, 1.15, 1.15),
        rot_deg=(0.0, 90.0, 0.0),
        normal_staerke=0.32,
        rough_mult=0.90,
        color_gain=0.72,
        color_sat=1.20,
        coat=0.05,
    )
    mat_schrank = _mat_einfach("mat_schrank_anthrazit", (0.095, 0.094, 0.096), rauheit=0.48)
    mat_fuge = _mat_einfach("mat_schrank_fuge", (0.020, 0.020, 0.021), rauheit=0.68)
    mat_wand = mat_pbr_polyhaven(
        "mat_kuechenwand",
        "beige_wall_001",
        scale=(0.8, 0.8, 0.8),
        normal_staerke=0.22,
        rough_mult=1.08,
        color_gain=0.96,
        color_sat=0.55,
    )
    mat_decke = _mat_einfach("mat_decke", (0.86, 0.83, 0.79), rauheit=0.88)
    mat_fliese = _mat_einfach("mat_bodenfliese", (0.60, 0.55, 0.49), rauheit=0.50, coat=0.06, coat_rough=0.32)
    mat_kochfeld = _mat_einfach("mat_kochfeld", (0.010, 0.010, 0.012), rauheit=0.025, coat=1.0, coat_rough=0.015)
    mat_kochzone = _mat_einfach("mat_kochzone", (0.42, 0.42, 0.44), rauheit=0.15)
    mat_ofen_glas = _mat_einfach("mat_ofen_glas", (0.012, 0.012, 0.014), rauheit=0.03, coat=1.0, coat_rough=0.018)
    mat_armatur = _mat_einfach("mat_armatur_schwarz", (0.035, 0.035, 0.038), rauheit=0.26, metall=0.88)
    mat_weiss_lack = _mat_einfach("mat_weiss_rahmen", (0.88, 0.88, 0.87), rauheit=0.28)
    mat_led_warm = _mat_einfach(
        "mat_led_warm", (1.0, 0.84, 0.56), rauheit=0.2, emission_srgb=(1.0, 0.72, 0.36), emission_staerke=18.0
    )
    mat_led_uhr = _mat_einfach(
        "mat_ofen_uhr", (0.85, 0.92, 1.0), rauheit=0.2, emission_srgb=(0.80, 0.90, 1.0), emission_staerke=4.5
    )

    # 1. Arbeitsplatte: Hauptzeile (x = -1.65..+0.92, y = -0.22..+0.44, Oberkante exakt z = 0.0)
    _quader("Arbeitsplatte_Haupt", -1.65, 0.92, -0.22, 0.44, -0.040, 0.000, mat_eiche_platte, bevel_w=0.0025)
    # L-Schenkel links unter dem Fenster (x = -1.65..-0.98, y = -1.85..-0.22)
    _quader("Arbeitsplatte_Links", -1.65, -0.98, -1.85, -0.219, -0.040, 0.000, mat_eiche_platte, bevel_w=0.0025)

    # 2. Eichen-Nischenrueckwand (z = 0.0 .. 0.50 m -> Oberschraenke auf moderner 50-cm-Nischenhoehe!)
    _quader("Nische_Hinten", -1.65, 0.92, 0.422, 0.445, 0.000, 0.502, mat_eiche_wand, bevel_w=0.001)
    _quader("Nische_Links_Ecke", -1.65, -1.628, -0.35, 0.445, 0.000, 0.502, mat_eiche_wand, bevel_w=0.001)

    # 3. Unterschraenke (grifflos matt-anthrazit, mit schwarzer Griffmulde unter der Arbeitsplatte)
    _quader("Unterschrank_Korpus", -1.62, 0.92, -0.19, 0.42, -0.88, -0.040, mat_fuge, bevel_w=0.0)
    for i, (xa, xb) in enumerate(((-0.96, -0.35), (-0.346, 0.28), (0.284, 0.916))):
        _quader(f"Unterschrank_Oben_{i}", xa, xb, -0.212, -0.190, -0.34, -0.068, mat_schrank, bevel_w=0.0012)
        _quader(f"Unterschrank_Unten_{i}", xa, xb, -0.212, -0.190, -0.78, -0.365, mat_schrank, bevel_w=0.0012)
    _quader("Unterschrank_Links", -1.62, -1.00, -1.82, -0.22, -0.88, -0.068, mat_schrank, bevel_w=0.0012)

    # 4. Oberschraenke ueber Hauptzeile (4 grifflose Tueren, z = 0.50 .. 1.18 m, Tiefe 36 cm)
    _quader("Oberschrank_Korpus", -1.58, 0.92, 0.08, 0.445, 0.500, 1.185, mat_fuge, bevel_w=0.0)
    tuer_xs = (-1.58, -0.955, -0.33, 0.295, 0.92)
    for i in range(4):
        _quader(
            f"Oberschrank_Tuer_{i}",
            tuer_xs[i] + 0.002,
            tuer_xs[i + 1] - 0.002,
            0.062,
            0.084,
            0.500,
            1.185,
            mat_schrank,
            bevel_w=0.0012,
        )
    _quader("Deckenblende", -1.58, 2.15, 0.062, 0.445, 1.188, 1.44, mat_schrank, bevel_w=0.001)

    # Warmweisse LED-Lichtleiste unter den Oberschraenken (2700 K, markanter warmer Goldstreifen an der Eiche)
    _quader("LED_Unterbau_Profil", -1.52, 0.90, 0.365, 0.384, 0.495, 0.500, mat_led_warm, bevel_w=0.0)
    flaechenlicht(
        "LED_Nische_Links",
        ort_m=(-0.55, 0.35, 0.488),
        ziel_m=(-0.55, 0.42, 0.14),
        leistung_w=26.0,
        groesse_x=1.25,
        groesse_y=0.030,
        farbe=(1.0, 0.68, 0.32),
        spread_deg=110.0,
    )
    flaechenlicht(
        "LED_Nische_Rechts",
        ort_m=(0.45, 0.35, 0.488),
        ziel_m=(0.45, 0.42, 0.14),
        leistung_w=26.0,
        groesse_x=0.95,
        groesse_y=0.030,
        farbe=(1.0, 0.68, 0.32),
        spread_deg=110.0,
    )

    # 5. Hochschrank rechts mit eingebautem schwarzen Backofen und beleuchteter Eichen-Regalnische darueber
    _quader("Hochschrank_Korpus", 0.92, 2.15, -0.19, 0.445, -0.88, 1.188, mat_fuge, bevel_w=0.0)
    _quader("Ofen_Auszug_Oben", 0.924, 1.516, -0.212, -0.190, -0.40, 0.008, mat_schrank, bevel_w=0.0012)
    _quader("Ofen_Auszug_Unten", 0.924, 1.516, -0.212, -0.190, -0.82, -0.406, mat_schrank, bevel_w=0.0012)
    _quader("Backofen_Rahmen", 0.926, 1.514, -0.214, -0.190, 0.012, 0.595, mat_ofen_glas, bevel_w=0.002)
    _quader("Backofen_Griff", 0.975, 1.465, -0.246, -0.232, 0.460, 0.476, mat_armatur, bevel_w=0.002)
    _quader("Backofen_Griff_Halter_L", 0.985, 1.000, -0.235, -0.212, 0.462, 0.474, mat_armatur, bevel_w=0.001)
    _quader("Backofen_Griff_Halter_R", 1.440, 1.455, -0.235, -0.212, 0.462, 0.474, mat_armatur, bevel_w=0.001)
    _quader("Backofen_Uhr", 1.190, 1.250, -0.216, -0.214, 0.538, 0.554, mat_led_uhr, bevel_w=0.0)
    _quader("Kuehlschrank_Tuer", 1.524, 2.146, -0.212, -0.190, -0.82, 0.598, mat_schrank, bevel_w=0.0012)

    # Offene beleuchtete Eichen-Regalnische ueber den Hochschraenken (z = 0.602..1.185)
    _quader("Regal_Rueckwand", 0.93, 2.14, 0.36, 0.385, 0.602, 1.185, mat_eiche_wand, bevel_w=0.001)
    _quader("Regal_Boden", 0.93, 2.14, -0.205, 0.38, 0.598, 0.614, mat_eiche_wand, bevel_w=0.001)
    _quader("Regal_Links", 0.922, 0.938, -0.205, 0.38, 0.598, 1.185, mat_schrank, bevel_w=0.001)
    _quader("Regal_Mitte", 1.515, 1.528, -0.205, 0.38, 0.602, 1.185, mat_schrank, bevel_w=0.001)
    _quader("Regal_Decke", 0.93, 2.14, -0.205, 0.38, 1.175, 1.188, mat_schrank, bevel_w=0.001)
    # Warme Spots in der Holz-Regalnische (wie im Referenzfoto!)
    flaechenlicht(
        "RegalSpot_L",
        ort_m=(1.22, 0.14, 1.16),
        ziel_m=(1.22, 0.32, 0.62),
        leistung_w=16.0,
        groesse_x=0.05,
        groesse_y=0.05,
        farbe=(1.0, 0.70, 0.36),
        spread_deg=65.0,
    )
    flaechenlicht(
        "RegalSpot_R",
        ort_m=(1.82, 0.14, 1.16),
        ziel_m=(1.82, 0.32, 0.62),
        leistung_w=16.0,
        groesse_x=0.05,
        groesse_y=0.05,
        farbe=(1.0, 0.70, 0.36),
        spread_deg=65.0,
    )
    _erstelle_pflanze((1.66, 0.08, 0.614), skalierung=1.35, name="RegalPflanze")
    _erstelle_keramik_flasche((1.96, 0.10, 0.614), hoehe=0.19, radius=0.040, srgb=(0.16, 0.15, 0.14), name="RegalFlasche")

    # 6. Flaechenbuendiges schwarzes Induktionskochfeld (x = 0.12..0.72) mit feinen Kochzonen-Markierungen
    _quader("Induktionskochfeld", 0.12, 0.72, -0.10, 0.34, -0.002, 0.0012, mat_kochfeld, bevel_w=0.0008)
    for i, (kx, ky, kr) in enumerate(((0.27, 0.03, 0.075), (0.27, 0.21, 0.065), (0.56, 0.04, 0.085), (0.56, 0.22, 0.065))):
        bpy.ops.mesh.primitive_torus_add(
            major_radius=kr, minor_radius=0.0008, major_segments=48, minor_segments=8, location=(kx, ky, 0.0014)
        )
        kz = bpy.context.active_object
        kz.name = f"Kochzone_{i}"
        kz.scale = (1.0, 1.0, 0.15)
        bpy.ops.object.transform_apply(scale=True)
        kz.data.materials.append(mat_kochzone)

    # 7. Spuele + schwarze L-Armatur links am L-Schenkel
    _quader("Spuele_Rand", -1.52, -1.08, -1.35, -0.78, -0.003, 0.0015, mat_armatur, bevel_w=0.002)
    _quader("Spuele_Becken", -1.49, -1.11, -1.32, -0.81, -0.001, 0.0020, mat_fuge, bevel_w=0.001)
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.014, depth=0.31, location=(-1.55, -1.06, 0.155))
    hahn_v = bpy.context.active_object
    hahn_v.name = "Armatur_Saeule"
    for p in hahn_v.data.polygons:
        p.use_smooth = True
    hahn_v.data.materials.append(mat_armatur)
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.011, depth=0.22, location=(-1.44, -1.06, 0.30))
    hahn_h = bpy.context.active_object
    hahn_h.name = "Armatur_Auslauf"
    hahn_h.rotation_euler = (0.0, math.radians(90.0), 0.0)
    for p in hahn_h.data.polygons:
        p.use_smooth = True
    hahn_h.data.materials.append(mat_armatur)

    # 8. Dezente Kuechendetails an der Nische (Stehbrett, dunkle Dose, kleine Pflanze, Doppelsteckdose)
    _erstelle_stehendes_brett((0.82, 0.36, 0.0), rot_z_deg=-5.0)
    _erstelle_keramik_flasche((0.85, 0.19, 0.0), hoehe=0.115, radius=0.038, srgb=(0.18, 0.18, 0.19), name="KaffeeDose")
    _erstelle_keramik_flasche((-0.92, 0.31, 0.0), hoehe=0.145, radius=0.036, srgb=(0.22, 0.20, 0.19), name="EckenVase")
    _erstelle_keramik_flasche((-0.83, 0.33, 0.0), hoehe=0.115, radius=0.028, srgb=(0.56, 0.50, 0.44), name="EckenFlasche")
    _erstelle_pflanze((-1.00, 0.28, 0.0), skalierung=1.05, name="EckenPflanze")
    _quader("Steckdose_Rahmen", -1.628, -1.620, 0.04, 0.195, 0.14, 0.22, mat_weiss_lack, bevel_w=0.002)

    # 9. Raumhuelle: weisse linke Wand mit Fenster, Decke mit Einbauspots, Fliesenboden
    _quader("Wand_Links_Hinten", -1.68, -1.65, -0.10, 0.50, -0.88, 1.44, mat_wand, bevel_w=0.0)
    _quader("Wand_Links_Oben", -1.68, -1.65, -2.10, -0.10, 1.02, 1.44, mat_wand, bevel_w=0.0)
    _quader("Wand_Links_Unten", -1.68, -1.65, -2.10, -0.10, -0.88, 0.08, mat_wand, bevel_w=0.0)
    _quader("Fenster_Rahmen_O", -1.66, -1.59, -1.55, -0.10, 0.96, 1.02, mat_weiss_lack, bevel_w=0.002)
    _quader("Fenster_Rahmen_U", -1.66, -1.59, -1.55, -0.10, 0.08, 0.13, mat_weiss_lack, bevel_w=0.002)
    _quader("Fenster_Rahmen_M", -1.66, -1.59, -0.86, -0.79, 0.13, 0.96, mat_weiss_lack, bevel_w=0.002)
    _quader("KuechenDecke", -2.2, 2.4, -2.8, 0.6, 1.44, 1.48, mat_decke, bevel_w=0.0)
    _quader("KuechenBoden", -2.2, 2.4, -2.8, 0.6, -0.92, -0.88, mat_fliese, bevel_w=0.0)
    for i, (sx_s, sy_s) in enumerate(((-1.05, -0.95), (-0.40, -0.55), (0.25, -0.45), (0.95, -0.35))):
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.022, depth=0.006, location=(sx_s, sy_s, 1.438))
        sp = bpy.context.active_object
        sp.name = f"DeckenSpot_{i}"
        sp.data.materials.append(mat_led_warm)

    # 10. Lichtstimmung: kuehleres Abend-/Nachmittags-Fensterlicht links + warme 2700-K-LEDs an der Nische
    welt_hdri("lebombo_2k.hdr", staerke=0.14, rotation_z_deg=110.0)

    flaechenlicht(
        "FensterTageslicht",
        ort_m=(-1.48, -0.95, 0.56),
        ziel_m=(-0.25, 0.02, 0.04),
        leistung_w=34.0,
        groesse_x=1.05,
        groesse_y=0.78,
        farbe=(0.82, 0.91, 1.0),
        spread_deg=85.0,
    )
    flaechenlicht(
        "DeckenWarmFill",
        ort_m=(0.20, -0.72, 1.32),
        ziel_m=(0.0, 0.08, 0.04),
        leistung_w=12.0,
        groesse_x=1.40,
        groesse_y=0.90,
        farbe=(1.0, 0.86, 0.68),
        spread_deg=115.0,
    )


# ---------------------------------------------------------------------------
# Szenen-Definitionen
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
        setze_kamera(ort_m=(0.41, -0.70, 0.43), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=85.0, blende=11.0)

    elif szene == "studio-vorn":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.40)
        setze_kamera(ort_m=(0.0, -0.73, 0.32), ziel_m=(0.0, -0.015, 0.030), brennweite_mm=90.0, blende=11.0)

    elif szene == "studio-seite":
        # Hohlkehle steht genau hinter der linken Seite (-x), waehrend Kamera von +x blickt
        baue_studio(schema, hohlkehle_rot_z=90.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        # Rechtes Profil: zeigt die 30°-Front links, USB-C-Oeffnung, Plattenspalt und Fuesse komplett
        setze_kamera(ort_m=(1.02, -0.005, 0.048), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=105.0, blende=14.0)

    elif szene == "studio-oben":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.40)
        # Draufsicht mit minimalem Versatz nach vorn, ganze Waage mit sauberem Rand
        setze_kamera(ort_m=(0.0, -0.055, 1.08), ziel_m=(0.0, 0.0, 0.030), brennweite_mm=95.0, blende=14.0)

    elif szene == "studio-hinten-unten":
        baue_studio(schema, hohlkehle_rot_z=33.0)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        h_platte = meta["geraet"]["hoehe"] * MM
        # Wenn USB hinten auf der Rueckplatine sitzt, Rueckwand zur Kamera (+32 deg) zeigen
        hat_rueck_usb = "usb_buchse" in meta["teile"] or "rueckplatine" in meta["teile"]
        dreh_z = 32.0 if hat_rueck_usb else -30.0
        root.rotation_euler = (math.radians(180.0), 0.0, math.radians(dreh_z))
        root.location = (0.0, 0.0, h_platte)
        flaechenlicht(
            "BodenAkzent",
            ort_m=(0.55, -0.58, 0.45),
            ziel_m=(0.0, 0.0, 0.03),
            leistung_w=8.0,
            groesse_x=0.55,
            groesse_y=0.45,
            spread_deg=95.0,
        )
        setze_kamera(ort_m=(0.43, -0.66, 0.37), ziel_m=(0.0, 0.005, 0.028), brennweite_mm=85.0, blende=11.0)

    # --- 2. NAHAUFNAHMEN ---
    elif szene == "nah-display-knopf":
        baue_studio(schema, hohlkehle_rot_z=15.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.40)
        d_mitte = Vector(meta["display"]["mitte"]) * MM
        k_mitte = Vector(meta["geraet"]["knopf_mitte_front"]) * MM
        ziel = d_mitte.lerp(k_mitte, 0.44)
        setze_kamera(ort_m=(0.115, -0.46, 0.26), ziel_m=tuple(ziel), brennweite_mm=100.0, blende=8.0)

    elif szene == "nah-fuge-platte":
        baue_studio(schema, hohlkehle_rot_z=45.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        knick_y = meta["geraet"]["knick_y_gespiegelt"] * MM
        deck_z = meta["geraet"]["deck_hoehe"] * MM
        ziel = (0.068, knick_y + 0.016, deck_z + 0.002)
        flaechenlicht(
            "FugenStreif",
            ort_m=(0.48, 0.42, 0.32),
            ziel_m=ziel,
            leistung_w=8.0,
            groesse_x=0.40,
            groesse_y=0.20,
            spread_deg=70.0,
        )
        setze_kamera(ort_m=(0.280, -0.265, 0.155), ziel_m=ziel, brennweite_mm=105.0, blende=8.0)

    elif szene == "nah-drehknopf":
        baue_studio(schema, hohlkehle_rot_z=35.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.30)
        k_oben = Vector(meta["geraet"]["knopf_oberkante"]) * MM
        k_front = Vector(meta["geraet"]["knopf_mitte_front"]) * MM
        ziel = k_front.lerp(k_oben, 0.42)
        # Seitliches Streiflicht statt Licht im Spiegelungswinkel der Front -> Rillen klar, Schwarz satt
        flaechenlicht(
            "KnopfStreif",
            ort_m=(0.46, -0.05, 0.24),
            ziel_m=tuple(ziel),
            leistung_w=6.5,
            groesse_x=0.28,
            groesse_y=0.22,
            spread_deg=70.0,
        )
        setze_kamera(ort_m=(0.185, -0.260, 0.150), ziel_m=tuple(ziel), brennweite_mm=105.0, blende=6.3)

    # --- 3. EXPLOSIONSBILD ---
    elif szene == "explosion":
        baue_studio(schema, boden_z=-0.028, hohlkehle_rot_z=40.0, fuer_explosion=True)
        _, objekte, meta = lade_waage(variante, schema, bild1, alle_teile=True, emission_staerke=1.45)

        vf = Vector((0.0, -0.94, -0.22)).normalized()
        z_geh = 0.186

        versatz: dict[str, Vector] = {
            "fuesse": Vector((0.0, 0.0, -0.018)),
            "boden": Vector((0.0, 0.0, 0.0)),
            "kabel_zelle": Vector((0.0, 0.0, 0.002)),
            "kabel_akku": Vector((0.0, 0.0, 0.004)),
            "kabel_rueck": Vector((0.0, 0.0, 0.005)),
            "m6_fest": Vector((0.0, 0.0, -0.008)),
            "anschlagschraube": Vector((0.0, 0.0, 0.010)),
            "fangbolzen": Vector((0.0, 0.0, 0.014)),
            "alu_fest": Vector((0.0, 0.0, 0.018)),
            "rueckplatine": Vector((0.0, 0.0, 0.024)),
            "usb_buchse": Vector((0.0, 0.0, 0.024)),
            "rp_bauraum": Vector((0.0, 0.0, 0.024)),
            "akku": Vector((0.0, 0.0, 0.032)),
            "akkupolster": Vector((0.0, 0.0, 0.048)),
            "akkudeckel": Vector((0.0, 0.0, 0.064)),
            "zelle_fest": Vector((0.0, 0.0, 0.052)),
            "zelle_mitte": Vector((0.0, 0.0, 0.052)),
            "zelle_last": Vector((0.0, 0.0, 0.052)),
            "alu_last": Vector((0.0, 0.0, 0.078)),
            "m6_last": Vector((0.0, 0.0, 0.092)),
            "traeger": Vector((0.0, 0.0, 0.108)),
            "gehaeuse": Vector((0.0, 0.0, z_geh)),
            "kragen": Vector((0.0, 0.0, 0.244)),
            "magnete": Vector((0.0, 0.0, 0.270)),
            "platte": Vector((0.0, 0.0, 0.296)),
            "platine": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "bauteile": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "loetseite": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "drehgeber": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "usb": Vector((0.0, 0.0, 0.024)) if "rueckplatine" in objekte else Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "stecker": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "stecker_zelle": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "stecker_akku": Vector((0.0, 0.0, z_geh)) + vf * 0.075,
            "klemmrahmen": Vector((0.0, 0.0, z_geh)) + vf * 0.138,
            "display": Vector((0.0, 0.0, z_geh)) + vf * 0.200,
            "display_aktiv": Vector((0.0, 0.0, z_geh)) + vf * 0.200,
            "displaykabel": Vector((0.0, 0.0, z_geh)) + vf * 0.200,
            "front": Vector((0.0, 0.0, z_geh)) + vf * 0.270,
            "achsbund": Vector((0.0, 0.0, z_geh)) + vf * 0.305,
            "drehknopf": Vector((0.0, 0.0, z_geh)) + vf * 0.350,
        }
        for name, obj in objekte.items():
            if name in versatz:
                obj.location += versatz[name]

        setze_kamera(ort_m=(1.04, -1.24, 0.72), ziel_m=(-0.02, -0.10, 0.165), brennweite_mm=85.0, blende=16.0)

    # --- 4. MARKETINGBILDER IN DER MODERNEN KUECHE ---
    elif szene == "kueche-abwiegen":
        baue_kuechenumgebung(fenster_links=True)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-26.0))
        root.location = (-0.48, 0.03, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["mitte"]) * MM) + root.location
        erstelle_schuessel_mit_mehl(tuple(p_welt), mit_mehl=True, skalierung=0.84, farbe_srgb=(0.76, 0.73, 0.69))

        erstelle_brett((-0.78, 0.10, 0.0), rot_z_deg=6.0, breite=0.22, tiefe=0.16, dicke=0.017)
        erstelle_loeffel((-0.75, 0.06, 0.017), rot_z_deg=-18.0)

        # 32 mm Vollformat f/2.8: komplette Waage + Mehlschuessel links-unten scharf, rechts & oben die ganze moderne Kueche
        setze_kamera(
            ort_m=(-0.82, -0.68, 0.24),
            ziel_m=(-0.22, 0.10, 0.14),
            brennweite_mm=32.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-schraeg-oben":
        baue_kuechenumgebung(fenster_links=True)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-16.0))
        root.location = (-0.42, 0.04, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        d_welt = rot_m @ (Vector(meta["display"]["mitte"]) * MM) + root.location

        erstelle_brett((-0.12, 0.10, 0.0), rot_z_deg=-6.0, breite=0.22, tiefe=0.175, dicke=0.017)
        erstelle_schuessel_mit_mehl(
            (-0.09, 0.135, 0.017),
            mit_mehl=True,
            skalierung=0.46,
            farbe_srgb=(0.24, 0.23, 0.23),
            name_prefix="KleineSchale",
        )
        erstelle_loeffel((-0.15, 0.048, 0.017), rot_z_deg=14.0)

        setze_kamera(
            ort_m=(-0.64, -0.62, 0.46),
            ziel_m=(-0.16, 0.10, 0.05),
            brennweite_mm=38.0,
            blende=3.2,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-beide-farben":
        baue_kuechenumgebung(fenster_links=True)
        r1, _, _ = lade_waage(variante, "graphit", bild1, emission_staerke=1.55, prefix="waage_graphit")
        r1.location = (-0.42, 0.02, 0.0)
        r1.rotation_euler = (0.0, 0.0, math.radians(-6.0))

        r2, _, _ = lade_waage(variante, "weiss", bild2, emission_staerke=1.55, prefix="waage_weiss")
        r2.location = (-0.12, 0.05, 0.0)
        r2.rotation_euler = (0.0, 0.0, math.radians(-20.0))

        setze_kamera(
            ort_m=(-0.60, -0.88, 0.25),
            ziel_m=(-0.14, 0.12, 0.16),
            brennweite_mm=35.0,
            blende=3.5,
            fokus_punkt_m=(-0.27, -0.04, 0.035),
        )

    elif szene == "kueche-hochformat":
        baue_kuechenumgebung(fenster_links=True)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.location = (-0.48, 0.03, 0.0)
        root.rotation_euler = (0.0, 0.0, math.radians(-24.0))

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["mitte"]) * MM) + root.location
        erstelle_schuessel_mit_mehl(tuple(p_welt), mit_mehl=True, skalierung=0.84, farbe_srgb=(0.76, 0.73, 0.69))

        setze_kamera(
            ort_m=(-0.80, -0.80, 0.25),
            ziel_m=(-0.34, 0.08, 0.23),
            brennweite_mm=30.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-breit-16x9":
        baue_kuechenumgebung(fenster_links=True)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.location = (-0.14, 0.02, 0.0)
        root.rotation_euler = (0.0, 0.0, math.radians(18.0))

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        d_welt = rot_m @ (Vector(meta["display"]["mitte"]) * MM) + root.location

        # Waage sauber komplett im rechten Bilddrittel, links ruhige moderne Kueche fuer spaeteren Text
        setze_kamera(
            ort_m=(0.14, -0.82, 0.25),
            ziel_m=(-0.42, 0.06, 0.14),
            brennweite_mm=35.0,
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
    exposure = -0.15 if args.szene.startswith("kueche-") else -0.15
    konfiguriere_cycles(breite, hoehe, args.samples, exposure=exposure)
    if args.szene.startswith("kueche-"):
        konfiguriere_objektiv_optik(verzeichnung=-0.004, dispersion=0.0018)
    else:
        konfiguriere_objektiv_optik(verzeichnung=-0.0015, dispersion=0.0008)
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

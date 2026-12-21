"""Blender-Skript fuer fotorealistische Studio-, Nah-, Explosions- und Kuechenbilder der Styr-Waage.

Aufruf (Blender 5.2 ohne Oberflaeche):
    blender -b -P renderings\\szene.py -- --szene studio-dreiviertel --schema graphit --variante blende --bildschirm wiegen.png --aufloesung 2400x1600 --ausgabe renderings\\bilder\\studio-dreiviertel-graphit.png
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import random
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
PLATTE = "petg"          # petg, alu oder stein; setzt main() aus --platte
HAUBE = "petg"           # petg oder metall (gehaeuse/metallhaube.py); setzt main() aus --haube

# Teile, die im zusammengebauten Zustand aussen oder durch Fugen/Oeffnungen sichtbar sind
SICHTBAR_AUSSEN = {
    "gehaeuse",
    "boden",
    "front",
    "platte",
    "unterrahmen",
    "deckplatte",
    "kleber",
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
    "fangschraube",
    "buegel",
    "fangbolzen",
    "magnete",
    "stirnteil",
    "kleber_stirn",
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
    ap.add_argument("--platte", default="petg", choices=["petg", "alu", "stein"])
    ap.add_argument("--haube", default="petg", choices=["petg", "metall"])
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
    schicht_staerke: float = 0.72,
    rauheit: float = 0.45,
    bevel_mm: float = 0.18,
    z_naht_xy: tuple[float, float] | None = None,
) -> bpy.types.Material:
    """Authentisches FDM-gedrucktes PETG (Duese 0,4 mm, Schichthoehe 0,20 mm, strukturiertes PEI-Blech):
    - Seitenwaende & Fasen: 0,20-mm-Schichtlinien entlang der realen druck_achse, physikalische
      Glanzlicht-Anisotropie quer zu den Schichten sowie feine reale Schicht-zu-Schicht-Extrusionsvarianz
      (ohne Moire, auch bei 2400 px Totale im Streiflicht erkennbar).
    - Bettflaechen (dot(N, druck_achse) < -0.90): weiche, matte Pulverbeschichtungs-PEI-Struktur
      (kein Glitzersand, kein Sandpapier).
    - Top-Layer-Flaechen (dot(N, druck_achse) > 0.90): dezente 45-Grad-Bahnen (0,42 mm).
    - Optionale kaum sichtbare Z-Naht an einer unauffaelligen Hinterkante.
    """
    mat, nt, bsdf, _ = _neues_material(name)
    col = rgb_linear(srgb)
    helligkeit = (srgb[0] + srgb[1] + srgb[2]) / 3.0
    bsdf.inputs["Base Color"].default_value = col
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["IOR"].default_value = 1.49
    # Kein kuenstlicher Spritzguss-Klarlack: reines seidig-mattes PETG
    bsdf.inputs["Specular IOR Level"].default_value = 0.31 if helligkeit < 0.15 else (0.33 if helligkeit < 0.5 else 0.42)
    bsdf.inputs["Coat Weight"].default_value = 0.0

    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = bevel_mm * MM
    bevel.location = (-360, -260)

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    texcoord.location = (-1650, 0)

    # Organische, weich gerundete PEI-Struktur (~0,36 mm Primaer-Mulden + ~0,16 mm Feinanteil, kein Sandpapier)
    noise_warp = nt.nodes.new("ShaderNodeTexNoise")
    noise_warp.inputs["Scale"].default_value = 1650.0
    noise_warp.inputs["Detail"].default_value = 3.0
    noise_warp.inputs["Roughness"].default_value = 0.52
    noise_warp.location = (-1400, 180)
    nt.links.new(texcoord.outputs["Object"], noise_warp.inputs["Vector"])

    warp_scale = nt.nodes.new("ShaderNodeVectorMath")
    warp_scale.operation = "SCALE"
    warp_scale.inputs["Scale"].default_value = 0.00018
    warp_scale.location = (-1180, 180)
    nt.links.new(noise_warp.outputs["Color"], warp_scale.inputs[0])

    warp_add = nt.nodes.new("ShaderNodeVectorMath")
    warp_add.operation = "ADD"
    warp_add.location = (-980, 140)
    nt.links.new(texcoord.outputs["Object"], warp_add.inputs[0])
    nt.links.new(warp_scale.outputs["Vector"], warp_add.inputs[1])

    vor_pei_1 = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_pei_1.feature = "SMOOTH_F1"
    vor_pei_1.inputs["Scale"].default_value = 2750.0
    vor_pei_1.inputs["Smoothness"].default_value = 0.36
    vor_pei_1.inputs["Randomness"].default_value = 0.90
    vor_pei_1.location = (-760, 200)
    nt.links.new(warp_add.outputs["Vector"], vor_pei_1.inputs["Vector"])

    vor_pei_2 = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_pei_2.feature = "SMOOTH_F1"
    vor_pei_2.inputs["Scale"].default_value = 6200.0
    vor_pei_2.inputs["Smoothness"].default_value = 0.30
    vor_pei_2.inputs["Randomness"].default_value = 0.92
    vor_pei_2.location = (-760, -20)
    nt.links.new(warp_add.outputs["Vector"], vor_pei_2.inputs["Vector"])

    mix_pei = nt.nodes.new("ShaderNodeMath")
    mix_pei.operation = "MULTIPLY_ADD"
    mix_pei.inputs[1].default_value = 0.28
    mix_pei.location = (-520, 100)
    nt.links.new(vor_pei_2.outputs["Distance"], mix_pei.inputs[0])
    nt.links.new(vor_pei_1.outputs["Distance"], mix_pei.inputs[2])

    noise_r = nt.nodes.new("ShaderNodeTexNoise")
    noise_r.inputs["Scale"].default_value = 1400.0
    noise_r.inputs["Detail"].default_value = 4.0
    noise_r.inputs["Roughness"].default_value = 0.55
    noise_r.location = (-980, 380)
    nt.links.new(texcoord.outputs["Object"], noise_r.inputs["Vector"])

    if druck_achse is not None:
        # 1. Hoehe h entlang der realen Druckachse (exakt 0,20 mm Schichthoehe)
        dot_pos = nt.nodes.new("ShaderNodeVectorMath")
        dot_pos.operation = "DOT_PRODUCT"
        dot_pos.inputs[1].default_value = tuple(druck_achse)
        dot_pos.location = (-1320, -240)
        nt.links.new(texcoord.outputs["Object"], dot_pos.inputs[0])

        mul_freq = nt.nodes.new("ShaderNodeMath")
        mul_freq.operation = "MULTIPLY"
        mul_freq.inputs[1].default_value = math.pi / 0.00020
        mul_freq.location = (-1120, -240)
        nt.links.new(dot_pos.outputs["Value"], mul_freq.inputs[0])

        sin_node = nt.nodes.new("ShaderNodeMath")
        sin_node.operation = "SINE"
        sin_node.location = (-940, -240)
        nt.links.new(mul_freq.outputs["Value"], sin_node.inputs[0])

        abs_sin = nt.nodes.new("ShaderNodeMath")
        abs_sin.operation = "ABSOLUTE"
        abs_sin.location = (-760, -240)
        nt.links.new(sin_node.outputs["Value"], abs_sin.inputs[0])

        # Konvexes Extrusionsraupen-Profil mit klarer Schichtkerbe
        pow_bead = nt.nodes.new("ShaderNodeMath")
        pow_bead.operation = "POWER"
        pow_bead.inputs[1].default_value = 0.48
        pow_bead.location = (-580, -240)
        nt.links.new(abs_sin.outputs["Value"], pow_bead.inputs[0])

        # Reale Schicht-zu-Schicht-Extrusionsvarianz (feines 1D-Layer-Banding entlang h, moirefrei bei 2400 px)
        noise_z_fast = nt.nodes.new("ShaderNodeTexNoise")
        noise_z_fast.noise_dimensions = "1D"
        noise_z_fast.inputs["Scale"].default_value = 1650.0
        noise_z_fast.inputs["Detail"].default_value = 2.0
        noise_z_fast.location = (-1120, -420)
        nt.links.new(dot_pos.outputs["Value"], noise_z_fast.inputs["W"])

        mod_z = nt.nodes.new("ShaderNodeMapRange")
        mod_z.inputs["From Min"].default_value = 0.25
        mod_z.inputs["From Max"].default_value = 0.75
        mod_z.inputs["To Min"].default_value = 0.72
        mod_z.inputs["To Max"].default_value = 1.24
        mod_z.location = (-840, -420)
        nt.links.new(noise_z_fast.outputs["Fac"], mod_z.inputs["Value"])

        # Subtile Mehr-Schicht-Periodizitaet (2..6 Schichten = 0,4..1,2 mm -> erzeugt seidige Schichtstreifung im Streiflicht)
        noise_z_band = nt.nodes.new("ShaderNodeTexNoise")
        noise_z_band.noise_dimensions = "1D"
        noise_z_band.inputs["Scale"].default_value = 620.0
        noise_z_band.inputs["Detail"].default_value = 3.0
        noise_z_band.inputs["Roughness"].default_value = 0.55
        noise_z_band.location = (-1120, -580)
        nt.links.new(dot_pos.outputs["Value"], noise_z_band.inputs["W"])

        # 2. Orientierungsmasken (Seitenwand/Fase, Bett-Seite, Top-Layer-Seite)
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        geom.location = (-1560, -760)
        vec_trans = nt.nodes.new("ShaderNodeVectorTransform")
        vec_trans.vector_type = "NORMAL"
        vec_trans.convert_from = "WORLD"
        vec_trans.convert_to = "OBJECT"
        vec_trans.location = (-1320, -760)
        nt.links.new(geom.outputs["Normal"], vec_trans.inputs["Vector"])

        dot_n = nt.nodes.new("ShaderNodeVectorMath")
        dot_n.operation = "DOT_PRODUCT"
        dot_n.inputs[1].default_value = tuple(druck_achse)
        dot_n.location = (-1100, -760)
        nt.links.new(vec_trans.outputs["Vector"], dot_n.inputs[0])

        abs_n = nt.nodes.new("ShaderNodeMath")
        abs_n.operation = "ABSOLUTE"
        abs_n.location = (-900, -760)
        nt.links.new(dot_n.outputs["Value"], abs_n.inputs[0])

        mask_seite = nt.nodes.new("ShaderNodeMapRange")
        mask_seite.clamp = True
        mask_seite.inputs["From Min"].default_value = 0.85
        mask_seite.inputs["From Max"].default_value = 0.96
        mask_seite.inputs["To Min"].default_value = 1.0
        mask_seite.inputs["To Max"].default_value = 0.0
        mask_seite.location = (-700, -760)
        nt.links.new(abs_n.outputs["Value"], mask_seite.inputs["Value"])

        # Bettflaeche: dot_n nahe -1.0 -> weiche matte PEI-Struktur
        mask_pei = nt.nodes.new("ShaderNodeMapRange")
        mask_pei.clamp = True
        mask_pei.inputs["From Min"].default_value = -0.96
        mask_pei.inputs["From Max"].default_value = -0.84
        mask_pei.inputs["To Min"].default_value = 1.0
        mask_pei.inputs["To Max"].default_value = 0.0
        mask_pei.location = (-700, -940)
        nt.links.new(dot_n.outputs["Value"], mask_pei.inputs["Value"])

        # Oberseite (Top-Layer beim Druck): dot_n nahe +1.0 -> dezente 45-Grad-Bahnen
        mask_top = nt.nodes.new("ShaderNodeMapRange")
        mask_top.clamp = True
        mask_top.inputs["From Min"].default_value = 0.84
        mask_top.inputs["From Max"].default_value = 0.96
        mask_top.inputs["To Min"].default_value = 0.0
        mask_top.inputs["To Max"].default_value = 1.0
        mask_top.location = (-700, -1120)
        nt.links.new(dot_n.outputs["Value"], mask_top.inputs["Value"])

        # 3. Physikalische Glanzlicht-Anisotropie quer zu den 0,2-mm-Schichten (Tangent = Projektion der druck_achse)
        cross_raupe = nt.nodes.new("ShaderNodeVectorMath")
        cross_raupe.operation = "CROSS_PRODUCT"
        cross_raupe.inputs[1].default_value = tuple(druck_achse)
        cross_raupe.location = (-1100, -1040)
        nt.links.new(vec_trans.outputs["Vector"], cross_raupe.inputs[0])

        cross_quer = nt.nodes.new("ShaderNodeVectorMath")
        cross_quer.operation = "CROSS_PRODUCT"
        cross_quer.location = (-900, -1040)
        nt.links.new(cross_raupe.outputs["Vector"], cross_quer.inputs[0])
        nt.links.new(vec_trans.outputs["Vector"], cross_quer.inputs[1])

        norm_quer = nt.nodes.new("ShaderNodeVectorMath")
        norm_quer.operation = "NORMALIZE"
        norm_quer.location = (-700, -1260)
        nt.links.new(cross_quer.outputs["Vector"], norm_quer.inputs[0])

        tan_world = nt.nodes.new("ShaderNodeVectorTransform")
        tan_world.vector_type = "VECTOR"
        tan_world.convert_from = "OBJECT"
        tan_world.convert_to = "WORLD"
        tan_world.location = (-460, -1260)
        nt.links.new(norm_quer.outputs["Vector"], tan_world.inputs["Vector"])
        nt.links.new(tan_world.outputs["Vector"], bsdf.inputs["Tangent"])

        mul_aniso = nt.nodes.new("ShaderNodeMath")
        mul_aniso.operation = "MULTIPLY"
        mul_aniso.inputs[1].default_value = 0.56
        mul_aniso.location = (-200, -1000)
        nt.links.new(mask_seite.outputs["Result"], mul_aniso.inputs[0])
        nt.links.new(mul_aniso.outputs["Value"], bsdf.inputs["Anisotropic"])

        # 4. 45-Grad-Bahnen (0,42 mm Linienbreite) in der realen Druckebene (orthogonal zu druck_achse)
        ax_v = Vector(druck_achse).normalized()
        ref_v = Vector((1.0, 0.0, 0.0)) if abs(ax_v.x) < 0.8 else Vector((0.0, 1.0, 0.0))
        u_eb = ax_v.cross(ref_v).normalized()
        v_eb = ax_v.cross(u_eb).normalized()
        diag_vec = (u_eb + v_eb).normalized()

        dot_bahn = nt.nodes.new("ShaderNodeVectorMath")
        dot_bahn.operation = "DOT_PRODUCT"
        dot_bahn.inputs[1].default_value = (diag_vec.x, diag_vec.y, diag_vec.z)
        dot_bahn.location = (-1120, 320)
        nt.links.new(texcoord.outputs["Object"], dot_bahn.inputs[0])

        mul_bahn = nt.nodes.new("ShaderNodeMath")
        mul_bahn.operation = "MULTIPLY"
        mul_bahn.inputs[1].default_value = math.pi / 0.00042
        mul_bahn.location = (-920, 320)
        nt.links.new(dot_bahn.outputs["Value"], mul_bahn.inputs[0])

        sin_bahn = nt.nodes.new("ShaderNodeMath")
        sin_bahn.operation = "SINE"
        sin_bahn.location = (-740, 320)
        nt.links.new(mul_bahn.outputs["Value"], sin_bahn.inputs[0])

        abs_bahn = nt.nodes.new("ShaderNodeMath")
        abs_bahn.operation = "ABSOLUTE"
        abs_bahn.location = (-560, 320)
        nt.links.new(sin_bahn.outputs["Value"], abs_bahn.inputs[0])

        pow_bahn = nt.nodes.new("ShaderNodeMath")
        pow_bahn.operation = "POWER"
        pow_bahn.inputs[1].default_value = 0.55
        pow_bahn.location = (-400, 320)
        nt.links.new(abs_bahn.outputs["Value"], pow_bahn.inputs[0])

        # 5. Schicht-Hoehenfeld (0,20 mm Raupe + sanfte Mehr-Schicht-Welle fuer Streiflicht-Lesbarkeit)
        mul_s1 = nt.nodes.new("ShaderNodeMath")
        mul_s1.operation = "MULTIPLY"
        mul_s1.location = (-360, -240)
        nt.links.new(pow_bead.outputs["Value"], mul_s1.inputs[0])
        nt.links.new(mod_z.outputs["Result"], mul_s1.inputs[1])

        add_band = nt.nodes.new("ShaderNodeMath")
        add_band.operation = "MULTIPLY_ADD"
        add_band.inputs[1].default_value = 0.18
        add_band.location = (-200, -280)
        nt.links.new(noise_z_band.outputs["Fac"], add_band.inputs[0])
        nt.links.new(mul_s1.outputs["Value"], add_band.inputs[2])

        # Optionale dezente Z-Naht an einer unauffaelligen Hinterkante (vertikale Mikro-Kerbe ~0,35 mm breit)
        hoehe_seite_out = add_band.outputs["Value"]
        if z_naht_xy is not None:
            sep_o = nt.nodes.new("ShaderNodeSeparateXYZ")
            nt.links.new(texcoord.outputs["Object"], sep_o.inputs["Vector"])
            dx_n = nt.nodes.new("ShaderNodeMath")
            dx_n.operation = "SUBTRACT"
            dx_n.inputs[1].default_value = z_naht_xy[0]
            nt.links.new(sep_o.outputs["X"], dx_n.inputs[0])
            dy_n = nt.nodes.new("ShaderNodeMath")
            dy_n.operation = "SUBTRACT"
            dy_n.inputs[1].default_value = z_naht_xy[1]
            nt.links.new(sep_o.outputs["Y"], dy_n.inputs[0])
            dx2 = nt.nodes.new("ShaderNodeMath")
            dx2.operation = "MULTIPLY"
            nt.links.new(dx_n.outputs["Value"], dx2.inputs[0])
            nt.links.new(dx_n.outputs["Value"], dx2.inputs[1])
            dy2 = nt.nodes.new("ShaderNodeMath")
            dy2.operation = "MULTIPLY"
            nt.links.new(dy_n.outputs["Value"], dy2.inputs[0])
            nt.links.new(dy_n.outputs["Value"], dy2.inputs[1])
            d2 = nt.nodes.new("ShaderNodeMath")
            d2.operation = "ADD"
            nt.links.new(dx2.outputs["Value"], d2.inputs[0])
            nt.links.new(dy2.outputs["Value"], d2.inputs[1])
            dist_naht = nt.nodes.new("ShaderNodeMath")
            dist_naht.operation = "SQRT"
            nt.links.new(d2.outputs["Value"], dist_naht.inputs[0])

            mask_naht = nt.nodes.new("ShaderNodeMapRange")
            mask_naht.clamp = True
            mask_naht.inputs["From Min"].default_value = 0.0
            mask_naht.inputs["From Max"].default_value = 0.00038
            mask_naht.inputs["To Min"].default_value = 0.30
            mask_naht.inputs["To Max"].default_value = 0.0
            nt.links.new(dist_naht.outputs["Value"], mask_naht.inputs["Value"])

            sub_naht = nt.nodes.new("ShaderNodeMath")
            sub_naht.operation = "SUBTRACT"
            nt.links.new(hoehe_seite_out, sub_naht.inputs[0])
            nt.links.new(mask_naht.outputs["Result"], sub_naht.inputs[1])
            hoehe_seite_out = sub_naht.outputs["Value"]

        mul_s2 = nt.nodes.new("ShaderNodeMath")
        mul_s2.operation = "MULTIPLY"
        mul_s2.location = (-40, -240)
        nt.links.new(hoehe_seite_out, mul_s2.inputs[0])
        nt.links.new(mask_seite.outputs["Result"], mul_s2.inputs[1])

        # 6. Rauheit Seitenwand: Kerben matter, Raupenruecken seidiger + reales Layer-Banding (±0,055)
        inv_bead = nt.nodes.new("ShaderNodeMapRange")
        inv_bead.clamp = True
        inv_bead.inputs["From Min"].default_value = 0.0
        inv_bead.inputs["From Max"].default_value = 1.0
        inv_bead.inputs["To Min"].default_value = min(0.72, rauheit + 0.11)
        inv_bead.inputs["To Max"].default_value = max(0.28, rauheit - 0.10)
        inv_bead.location = (-260, 440)
        nt.links.new(pow_bead.outputs["Value"], inv_bead.inputs["Value"])

        z_rough_shift = nt.nodes.new("ShaderNodeMapRange")
        z_rough_shift.clamp = True
        z_rough_shift.inputs["From Min"].default_value = 0.22
        z_rough_shift.inputs["From Max"].default_value = 0.78
        z_rough_shift.inputs["To Min"].default_value = -0.055
        z_rough_shift.inputs["To Max"].default_value = 0.055
        z_rough_shift.location = (-260, 620)
        nt.links.new(noise_z_band.outputs["Fac"], z_rough_shift.inputs["Value"])

        rough_seite = nt.nodes.new("ShaderNodeMath")
        rough_seite.operation = "ADD"
        rough_seite.use_clamp = True
        rough_seite.location = (-60, 480)
        nt.links.new(inv_bead.outputs["Result"], rough_seite.inputs[0])
        nt.links.new(z_rough_shift.outputs["Result"], rough_seite.inputs[1])

        # Rauheit Top-Layer (dezente 45-Grad-Bahnen-Modulation)
        rough_top = nt.nodes.new("ShaderNodeMapRange")
        rough_top.clamp = True
        rough_top.inputs["From Min"].default_value = 0.0
        rough_top.inputs["From Max"].default_value = 1.0
        rough_top.inputs["To Min"].default_value = min(0.68, rauheit + 0.07)
        rough_top.inputs["To Max"].default_value = max(0.32, rauheit - 0.06)
        rough_top.location = (-260, 260)
        nt.links.new(pow_bahn.outputs["Value"], rough_top.inputs["Value"])

        # Rauheit PEI-Bettflaeche (matt-seidig, organische Mulden, kein Glitzersand!)
        rough_pei = nt.nodes.new("ShaderNodeMapRange")
        rough_pei.clamp = True
        rough_pei.inputs["From Min"].default_value = 0.12
        rough_pei.inputs["From Max"].default_value = 0.82
        rough_pei.inputs["To Min"].default_value = max(0.36, rauheit - 0.06)
        rough_pei.inputs["To Max"].default_value = min(0.62, rauheit + 0.09)
        rough_pei.location = (-260, 80)
        nt.links.new(mix_pei.outputs["Value"], rough_pei.inputs["Value"])

        mix_r_top = nt.nodes.new("ShaderNodeMix")
        mix_r_top.data_type = "FLOAT"
        mix_r_top.location = (60, 340)
        nt.links.new(mask_top.outputs["Result"], mix_r_top.inputs["Factor"])
        nt.links.new(rough_seite.outputs["Value"], mix_r_top.inputs["A"])
        nt.links.new(rough_top.outputs["Result"], mix_r_top.inputs["B"])

        mix_rough = nt.nodes.new("ShaderNodeMix")
        mix_rough.data_type = "FLOAT"
        mix_rough.location = (200, 240)
        nt.links.new(mask_pei.outputs["Result"], mix_rough.inputs["Factor"])
        nt.links.new(mix_r_top.outputs["Result"], mix_rough.inputs["A"])
        nt.links.new(rough_pei.outputs["Result"], mix_rough.inputs["B"])
        nt.links.new(mix_rough.outputs["Result"], bsdf.inputs["Roughness"])

        # 7. Bump 1: 0,20-mm-Schichtlinien + Layer-Banding an Seitenwaenden & Fasen
        bump_layer = nt.nodes.new("ShaderNodeBump")
        bump_layer.inputs["Strength"].default_value = schicht_staerke
        bump_layer.inputs["Distance"].default_value = 0.000058
        bump_layer.location = (60, -240)
        nt.links.new(mul_s2.outputs["Value"], bump_layer.inputs["Height"])
        nt.links.new(bevel.outputs["Normal"], bump_layer.inputs["Normal"])

        # 8. Bump 2: weiche matte PEI-Bettstruktur + dezente 45-Grad-Bahnen auf Top-Layern
        mul_pei_m = nt.nodes.new("ShaderNodeMath")
        mul_pei_m.operation = "MULTIPLY"
        mul_pei_m.location = (-240, 20)
        nt.links.new(mix_pei.outputs["Value"], mul_pei_m.inputs[0])
        nt.links.new(mask_pei.outputs["Result"], mul_pei_m.inputs[1])

        mul_top_m = nt.nodes.new("ShaderNodeMath")
        mul_top_m.operation = "MULTIPLY"
        mul_top_m.location = (-240, -110)
        nt.links.new(pow_bahn.outputs["Value"], mul_top_m.inputs[0])
        nt.links.new(mask_top.outputs["Result"], mul_top_m.inputs[1])

        add_flaeche = nt.nodes.new("ShaderNodeMath")
        add_flaeche.operation = "MULTIPLY_ADD"
        add_flaeche.inputs[1].default_value = 0.72
        add_flaeche.location = (-40, 0)
        nt.links.new(mul_top_m.outputs["Value"], add_flaeche.inputs[0])
        nt.links.new(mul_pei_m.outputs["Value"], add_flaeche.inputs[2])

        bump_pei = nt.nodes.new("ShaderNodeBump")
        bump_pei.inputs["Strength"].default_value = 0.44
        bump_pei.inputs["Distance"].default_value = 0.000042
        bump_pei.location = (220, -240)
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


def mat_eloxal(name: str) -> bpy.types.Material:
    """Naturfarben eloxiertes AlMg3, gestrahlt (E6): gleichmäßig matt, feines Korn."""
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Base Color"].default_value = rgb_linear([0.78, 0.79, 0.80])
    bsdf.inputs["Metallic"].default_value = 0.90
    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 1400.0
    noise.inputs["Detail"].default_value = 4.0
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = 0.40
    mr.inputs["To Max"].default_value = 0.48
    nt.links.new(noise.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.6 * MM
    nt.links.new(bevel.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_edelstahl_gestrahlt(name: str) -> bpy.types.Material:
    """316L aus dem Laserschmelzen, glasperlgestrahlt und passiviert: seidenmatt, sehr feines Korn, keine Richtung."""
    mat, nt, bsdf, _ = _neues_material(name)
    # Edelstahl reflektiert etwa 55 % (F0 linear 0,55), das Strahlen macht ihn matt (Rauheit um 0,5)
    bsdf.inputs["Base Color"].default_value = rgb_linear([0.78, 0.78, 0.79])
    bsdf.inputs["Metallic"].default_value = 1.0
    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 2200.0
    noise.inputs["Detail"].default_value = 6.0
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = 0.46
    mr.inputs["To Max"].default_value = 0.54
    nt.links.new(noise.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])
    # Strahlkorn als feine Unebenheit
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.06
    bump.inputs["Distance"].default_value = 0.02 * MM
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.25 * MM
    nt.links.new(bevel.outputs["Normal"], bump.inputs["Normal"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_granit(name: str) -> bpy.types.Material:
    """Dunkler Granit (Nero Assoluto), geschliffen: fast schwarz, sehr feines graues Korn, seidenmatt."""
    mat, nt, bsdf, _ = _neues_material(name)
    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.inputs["Scale"].default_value = 1700.0
    nt.links.new(texcoord.outputs["Object"], vor.inputs["Vector"])
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 90.0
    noise.inputs["Detail"].default_value = 8.0
    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])
    # Korn: Voronoi-Abstand, Wolken: Noise; beides leise
    korn = nt.nodes.new("ShaderNodeValToRGB")
    korn.color_ramp.elements[0].position = 0.0
    korn.color_ramp.elements[0].color = rgb_linear([0.072, 0.072, 0.076])
    korn.color_ramp.elements[1].position = 0.55
    korn.color_ramp.elements[1].color = rgb_linear([0.052, 0.052, 0.056])
    el = korn.color_ramp.elements.new(0.8)
    el.color = rgb_linear([0.20, 0.20, 0.205])
    nt.links.new(vor.outputs["Distance"], korn.inputs["Fac"])
    wolke = nt.nodes.new("ShaderNodeMix")
    wolke.data_type = "RGBA"
    wolke.blend_type = "MULTIPLY"
    nt.links.new(korn.outputs["Color"], wolke.inputs[6])
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["To Min"].default_value = 0.85
    mr.inputs["To Max"].default_value = 1.15
    nt.links.new(noise.outputs["Fac"], mr.inputs["Value"])
    comb = nt.nodes.new("ShaderNodeCombineColor")
    for k in range(3):
        nt.links.new(mr.outputs["Result"], comb.inputs[k])
    nt.links.new(comb.outputs["Color"], wolke.inputs[7])
    wolke.inputs["Factor"].default_value = 1.0
    nt.links.new(wolke.outputs[2], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.30
    bsdf.inputs["Specular IOR Level"].default_value = 0.5
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 4
    bevel.inputs["Radius"].default_value = 0.4 * MM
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
    z_naht_map: dict[str, tuple[float, float]] = {
        "gehaeuse": (-0.092, 0.122),
        "platte": (-0.088, 0.114),
        "boden": (-0.092, 0.122),
    }
    naht = z_naht_map.get(teil_name)
    if info["gruppe"] == "druck":
        if rolle in ("front", "knopf", "stirn") and srgb[0] < 0.15:
            return mat_petg(
                mat_name, [0.100, 0.100, 0.109], info["druck_achse"],
                schicht_staerke=0.68, rauheit=0.46, bevel_mm=0.18, z_naht_xy=naht,
            )
        if schema == "weiss" and rolle in ("koerper", "platte"):
            return mat_petg(
                mat_name, [0.92, 0.925, 0.935], info["druck_achse"],
                schicht_staerke=0.86, rauheit=0.41, bevel_mm=0.18, z_naht_xy=naht,
            )
        if schema == "graphit" and rolle in ("koerper", "platte"):
            return mat_petg(
                mat_name, [0.198, 0.198, 0.214], info["druck_achse"],
                schicht_staerke=0.72, rauheit=0.45, bevel_mm=0.20, z_naht_xy=naht,
            )
        return mat_petg(
            mat_name, srgb, info["druck_achse"],
            schicht_staerke=0.70, rauheit=0.46, bevel_mm=0.18, z_naht_xy=naht,
        )

    if teil_name == "display":
        return mat_display_koerper(mat_name)
    if rolle == "metall":
        return mat_edelstahl_gestrahlt(mat_name)
    if rolle == "eloxal":
        return mat_eloxal(mat_name)
    if rolle == "granit":
        return mat_granit(mat_name)
    if rolle == "kleber":
        return mat_gummi(mat_name, [0.16, 0.16, 0.17])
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
    ordner = BUILD_DIR / ((variante if PLATTE == "petg" else f"{variante}-{PLATTE}") + ("-metall" if HAUBE == "metall" else ""))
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
    verlauf_y: bool = False,
) -> bpy.types.Object:
    ldata = bpy.data.lights.new(name, type="AREA")
    ldata.shape = "RECTANGLE"
    ldata.size = groesse_x
    ldata.size_y = groesse_y
    ldata.energy = leistung_w
    ldata.color = farbe
    ldata.spread = math.radians(spread_deg)

    if verlauf_y:
        # Sanfter Diffusor-Verlauf auf der Flaechenleuchte (wie echte Verlauf-Softbox ueber Glas & Front)
        ldata.use_nodes = True
        nt = ldata.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputLight")
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = (farbe[0], farbe[1], farbe[2], 1.0)
        geom = nt.nodes.new("ShaderNodeNewGeometry")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.interpolation = "EASE"
        ramp.color_ramp.elements[0].position = 0.08
        ramp.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        ramp.color_ramp.elements[1].position = 0.88
        ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(geom.outputs["Parametric"], sep.inputs["Vector"])
        nt.links.new(sep.outputs["Y"], ramp.inputs["Fac"])
        nt.links.new(ramp.outputs["Color"], em.inputs["Strength"])
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])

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
        # Heller, absolut einfarbiger Hintergrund ohne Verlauf (~#eceef0) + klares Kantenlicht fuer dunkle Teile
        srgb_bg = [0.955, 0.96, 0.968]
        welt_hdri(
            "studio_small_09_2k.hdr",
            staerke=0.09,
            rotation_z_deg=115.0,
            hintergrund_rgb=srgb_bg,
            hintergrund_staerke=2.15,
        )
        flaechenlicht("ExpKey", (-1.15, -1.05, 0.85), (0.0, -0.04, 0.22), 14.5, 1.15, 0.85, (1.0, 0.995, 0.985), 88.0)
        flaechenlicht("ExpFill", (1.25, -0.70, 0.58), (0.0, -0.04, 0.22), 5.8, 1.10, 0.80, (0.96, 0.98, 1.0), 110.0)
        # Langes, weiches Kanten-Streiflicht von hinten oben -> zeichnet alle Fasen und Kanten sauber nach
        flaechenlicht("ExpStripOben", (0.05, 0.95, 1.05), (0.0, -0.02, 0.22), 16.0, 2.20, 0.24, (1.0, 1.0, 1.0), 62.0)
        # Seitliches Kantenlicht rechts fuer Boden, Traeger, Gehaeuse und Knopf
        flaechenlicht("ExpStripRechts", (1.35, 0.40, 0.55), (0.0, 0.0, 0.20), 9.5, 0.30, 1.50, (0.97, 0.985, 1.0), 65.0)
        return

    # Studio-Hohlkehle: fuer Graphit helles ruhiges Studiograu, fuer Weiss klares Mittelhellgrau zur Kontur-Trennung;
    # indirekte Reflexionen gedaempft, damit Jet Black (#161618) und Anthrazit (#3a3a3e) satt bleiben.
    srgb_grund = [0.68, 0.69, 0.705] if schema == "weiss" else [0.91, 0.915, 0.922]

    mat = bpy.data.materials.new("mat_studio_hohlkehle")
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    lp = nt.nodes.new("ShaderNodeLightPath")

    bsdf_vis = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf_vis.inputs["Base Color"].default_value = rgb_linear(srgb_grund)
    bsdf_vis.inputs["Roughness"].default_value = 0.96
    bsdf_vis.inputs["Specular IOR Level"].default_value = 0.02
    bsdf_vis.inputs["Emission Color"].default_value = rgb_linear(srgb_grund)
    bsdf_vis.inputs["Emission Strength"].default_value = 0.16 if schema == "weiss" else 0.64

    bsdf_refl = nt.nodes.new("ShaderNodeBsdfDiffuse")
    bsdf_refl.inputs["Color"].default_value = rgb_linear([0.20, 0.205, 0.215])

    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(lp.outputs["Is Camera Ray"], mix.inputs["Fac"])
    nt.links.new(bsdf_refl.outputs["BSDF"], mix.inputs[1])
    nt.links.new(bsdf_vis.outputs["BSDF"], mix.inputs[2])
    nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])

    _erstelle_hohlkehle("StudioHohlkehle", mat, boden_z=boden_z, rot_z_deg=hohlkehle_rot_z)

    welt_hdri(
        "studio_small_09_2k.hdr",
        staerke=0.045,
        rotation_z_deg=118.0,
        hintergrund_rgb=srgb_grund,
        hintergrund_staerke=1.35 if schema == "graphit" else 0.78,
    )

    # 1. Weiches Hauptlicht von schraeg links-vorn (haelt die Flaechenwerte exakt bei ~#3a3a3e und ~#161618)
    flaechenlicht(
        "StudioKey",
        ort_m=(-1.08, -0.82, 0.56),
        ziel_m=(0.0, 0.0, 0.03),
        leistung_w=2.8 if schema == "graphit" else 6.6,
        groesse_x=0.80,
        groesse_y=0.55,
        farbe=(1.0, 0.992, 0.985),
        spread_deg=74.0,
    )
    # 2. Langes, schmales Streiflicht von hinten oben -> durchgehende feine Glanzlinien auf Fasen, Platte, Knick & Knopf
    flaechenlicht(
        "StudioStripOben",
        ort_m=(0.08, 0.66, 0.58),
        ziel_m=(0.0, -0.02, 0.034),
        leistung_w=4.4 if schema == "graphit" else 3.6,
        groesse_x=1.95,
        groesse_y=0.08,
        farbe=(1.0, 1.0, 1.0),
        spread_deg=38.0,
    )
    # 3. Seitlich-hinteres Kantenlicht rechts -> trennt Gehaeuseflanke, Frontfuge, Plattenkante und Knopfraendelung
    flaechenlicht(
        "StudioStripRechts",
        ort_m=(1.14, 0.16, 0.24),
        ziel_m=(0.02, -0.02, 0.03),
        leistung_w=2.5 if schema == "graphit" else 2.2,
        groesse_x=0.14,
        groesse_y=1.15,
        farbe=(0.96, 0.985, 1.0),
        spread_deg=44.0,
    )
    # 4. Weiches Aufhelllicht von rechts-vorn fuer feine Schattenzeichnung an Frontfuge und Spalt unter der Platte
    flaechenlicht(
        "StudioFill",
        ort_m=(0.98, -0.78, 0.36),
        ziel_m=(0.0, -0.02, 0.03),
        leistung_w=0.95 if schema == "graphit" else 2.1,
        groesse_x=0.82,
        groesse_y=0.52,
        farbe=(0.97, 0.985, 1.0),
        spread_deg=90.0,
    )
    # 5. Grosse weiche Verlaufsflaeche von vorn-oben -> ruhiger, fliessender Glanzverlauf ueber Displayglas und Front
    flaechenlicht(
        "FrontSweep",
        ort_m=(-0.28, -0.28, 1.08),
        ziel_m=(-0.01, -0.08, 0.028),
        leistung_w=0.45 if schema == "graphit" else 0.45,
        groesse_x=1.10,
        groesse_y=0.90,
        farbe=(0.97, 0.985, 1.0),
        spread_deg=56.0,
        verlauf_y=True,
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
    """Realistische matte Kalkstein-/Terrazzo-Arbeitsplatte mit sichtbarer mineralischer Textur und Poren."""
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Specular IOR Level"].default_value = 0.38
    bsdf.inputs["Coat Weight"].default_value = 0.04
    bsdf.inputs["Coat Roughness"].default_value = 0.36

    tc = nt.nodes.new("ShaderNodeTexCoord")

    # 1. Natuerliche Kalkstein-Wolken im realistischen Massstab (~20 cm)
    n_gross = nt.nodes.new("ShaderNodeTexNoise")
    n_gross.inputs["Scale"].default_value = 6.5
    n_gross.inputs["Detail"].default_value = 8.0
    n_gross.inputs["Roughness"].default_value = 0.65
    nt.links.new(tc.outputs["Object"], n_gross.inputs["Vector"])

    # 2. Mittlere mineralische Adern / Einschluesse (~3 cm)
    n_mittel = nt.nodes.new("ShaderNodeTexNoise")
    n_mittel.inputs["Scale"].default_value = 34.0
    n_mittel.inputs["Detail"].default_value = 7.0
    n_mittel.inputs["Roughness"].default_value = 0.68
    nt.links.new(tc.outputs["Object"], n_mittel.inputs["Vector"])

    # 3. Feine Quarz- und Kalkkoernung (Voronoi) -> sichtbar im Vordergrund neben der Waage!
    vor_korn = nt.nodes.new("ShaderNodeTexVoronoi")
    vor_korn.inputs["Scale"].default_value = 210.0
    vor_korn.inputs["Randomness"].default_value = 0.95
    nt.links.new(tc.outputs["Object"], vor_korn.inputs["Vector"])

    ramp_fleck = nt.nodes.new("ShaderNodeValToRGB")
    ramp_fleck.color_ramp.elements[0].position = 0.0
    ramp_fleck.color_ramp.elements[0].color = (1.0, 1.0, 1.0, 1.0)
    ramp_fleck.color_ramp.elements[1].position = 0.28
    ramp_fleck.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)
    nt.links.new(vor_korn.outputs["Distance"], ramp_fleck.inputs["Fac"])

    mix_col = nt.nodes.new("ShaderNodeMix")
    mix_col.data_type = "RGBA"
    mix_col.inputs["A"].default_value = rgb_linear((0.54, 0.525, 0.495))
    mix_col.inputs["B"].default_value = rgb_linear((0.68, 0.665, 0.632))
    nt.links.new(n_gross.outputs["Fac"], mix_col.inputs["Factor"])

    mix_mit = nt.nodes.new("ShaderNodeMix")
    mix_mit.data_type = "RGBA"
    mix_mit.inputs["B"].default_value = rgb_linear((0.46, 0.445, 0.420))
    mul_m = nt.nodes.new("ShaderNodeMath")
    mul_m.operation = "MULTIPLY"
    mul_m.inputs[1].default_value = 0.24
    nt.links.new(n_mittel.outputs["Fac"], mul_m.inputs[0])
    nt.links.new(mul_m.outputs["Value"], mix_mit.inputs["Factor"])
    nt.links.new(mix_col.outputs["Result"], mix_mit.inputs["A"])

    mix_korn = nt.nodes.new("ShaderNodeMix")
    mix_korn.data_type = "RGBA"
    mix_korn.inputs["B"].default_value = rgb_linear((0.39, 0.378, 0.358))
    mul_k = nt.nodes.new("ShaderNodeMath")
    mul_k.operation = "MULTIPLY"
    mul_k.inputs[1].default_value = 0.36
    nt.links.new(ramp_fleck.outputs["Color"], mul_k.inputs[0])
    nt.links.new(mul_k.outputs["Value"], mix_korn.inputs["Factor"])
    nt.links.new(mix_mit.outputs["Result"], mix_korn.inputs["A"])
    nt.links.new(mix_korn.outputs["Result"], bsdf.inputs["Base Color"])

    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.25
    mr.inputs["From Max"].default_value = 0.75
    mr.inputs["To Min"].default_value = 0.38
    mr.inputs["To Max"].default_value = 0.56
    nt.links.new(n_mittel.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], bsdf.inputs["Roughness"])

    add_b = nt.nodes.new("ShaderNodeMath")
    add_b.operation = "MULTIPLY_ADD"
    add_b.inputs[1].default_value = 0.45
    nt.links.new(vor_korn.outputs["Distance"], add_b.inputs[0])
    nt.links.new(n_mittel.outputs["Fac"], add_b.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.16
    bump.inputs["Distance"].default_value = 0.00045
    nt.links.new(add_b.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_keramik(
    name: str,
    srgb: tuple[float, float, float],
    rauheit: float = 0.34,
    mit_mehlstaub_z: float | None = None,
) -> bpy.types.Material:
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Roughness"].default_value = rauheit
    bsdf.inputs["Specular IOR Level"].default_value = 0.44
    bsdf.inputs["Coat Weight"].default_value = 0.12
    bsdf.inputs["Coat Roughness"].default_value = 0.26

    tc = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 210.0
    noise.inputs["Detail"].default_value = 5.0
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])

    # Feine mineralische Steingut-Sprenkel (wirkt echt handgetoepfert)
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.inputs["Scale"].default_value = 420.0
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])

    sprenkel_r = nt.nodes.new("ShaderNodeValToRGB")
    sprenkel_r.color_ramp.elements[0].position = 0.0
    sprenkel_r.color_ramp.elements[0].color = (1.0, 1.0, 1.0, 1.0)
    sprenkel_r.color_ramp.elements[1].position = 0.14
    sprenkel_r.color_ramp.elements[1].color = (0.0, 0.0, 0.0, 1.0)
    nt.links.new(vor.outputs["Distance"], sprenkel_r.inputs["Fac"])

    mix_ton = nt.nodes.new("ShaderNodeMix")
    mix_ton.data_type = "RGBA"
    mix_ton.inputs["A"].default_value = rgb_linear(srgb)
    mix_ton.inputs["B"].default_value = rgb_linear((srgb[0] * 0.62, srgb[1] * 0.58, srgb[2] * 0.54))
    mul_sp = nt.nodes.new("ShaderNodeMath")
    mul_sp.operation = "MULTIPLY"
    mul_sp.inputs[1].default_value = 0.42
    nt.links.new(sprenkel_r.outputs["Color"], mul_sp.inputs[0])
    nt.links.new(mul_sp.outputs["Value"], mix_ton.inputs["Factor"])

    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])

    if mit_mehlstaub_z is not None:
        # Subtiler Mehlstaub am oberen Rand/Innenbereich der Schuessel (mit unregelmaessigem Noise)
        n_staub = nt.nodes.new("ShaderNodeTexNoise")
        n_staub.inputs["Scale"].default_value = 68.0
        n_staub.inputs["Detail"].default_value = 6.0
        n_staub.inputs["Roughness"].default_value = 0.72
        nt.links.new(tc.outputs["Object"], n_staub.inputs["Vector"])

        band_lo = nt.nodes.new("ShaderNodeMapRange")
        band_lo.clamp = True
        band_lo.inputs["From Min"].default_value = mit_mehlstaub_z * 0.52
        band_lo.inputs["From Max"].default_value = mit_mehlstaub_z * 0.96
        band_lo.inputs["To Min"].default_value = 0.0
        band_lo.inputs["To Max"].default_value = 1.0
        nt.links.new(sep.outputs["Z"], band_lo.inputs["Value"])

        ramp_st = nt.nodes.new("ShaderNodeValToRGB")
        ramp_st.color_ramp.elements[0].position = 0.48
        ramp_st.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
        ramp_st.color_ramp.elements[1].position = 0.76
        ramp_st.color_ramp.elements[1].color = (0.62, 0.62, 0.62, 1.0)
        nt.links.new(n_staub.outputs["Fac"], ramp_st.inputs["Fac"])

        mul_st = nt.nodes.new("ShaderNodeMath")
        mul_st.operation = "MULTIPLY"
        nt.links.new(band_lo.outputs["Result"], mul_st.inputs[0])
        nt.links.new(ramp_st.outputs["Color"], mul_st.inputs[1])

        mix_st = nt.nodes.new("ShaderNodeMix")
        mix_st.data_type = "RGBA"
        mix_st.inputs["B"].default_value = rgb_linear((0.96, 0.945, 0.905))
        nt.links.new(mul_st.outputs["Value"], mix_st.inputs["Factor"])
        nt.links.new(mix_ton.outputs["Result"], mix_st.inputs["A"])
        nt.links.new(mix_st.outputs["Result"], bsdf.inputs["Base Color"])

        mix_r = nt.nodes.new("ShaderNodeMix")
        mix_r.data_type = "FLOAT"
        mix_r.inputs["A"].default_value = rauheit
        mix_r.inputs["B"].default_value = 0.98
        nt.links.new(mul_st.outputs["Value"], mix_r.inputs["Factor"])
        nt.links.new(mix_r.outputs["Result"], bsdf.inputs["Roughness"])
    else:
        nt.links.new(mix_ton.outputs["Result"], bsdf.inputs["Base Color"])

    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.inputs[1].default_value = 1650.0
    nt.links.new(sep.outputs["Z"], mul.inputs[0])
    sin = nt.nodes.new("ShaderNodeMath")
    sin.operation = "SINE"
    nt.links.new(mul.outputs["Value"], sin.inputs[0])

    mix = nt.nodes.new("ShaderNodeMath")
    mix.operation = "MULTIPLY_ADD"
    mix.inputs[1].default_value = 0.26
    nt.links.new(sin.outputs["Value"], mix.inputs[0])
    nt.links.new(noise.outputs["Fac"], mix.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    bump.inputs["Distance"].default_value = 0.00025
    nt.links.new(mix.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def mat_mehl(name: str = "mat_mehl") -> bpy.types.Material:
    """Trockenes, pudrig-mattes Weizenmehl mit feiner Koernung, kleinen Kluempchen und samtigem Streulicht-Sheen."""
    mat, nt, bsdf, _ = _neues_material(name)
    bsdf.inputs["Roughness"].default_value = 1.0
    bsdf.inputs["Specular IOR Level"].default_value = 0.03
    bsdf.inputs["Sheen Weight"].default_value = 0.72
    bsdf.inputs["Sheen Roughness"].default_value = 0.88
    bsdf.inputs["Subsurface Weight"].default_value = 0.14
    bsdf.inputs["Subsurface Scale"].default_value = 0.0022

    tc = nt.nodes.new("ShaderNodeTexCoord")

    # 1. Mittlere pudrige Wellen/Kluempchen (~6 mm)
    n1 = nt.nodes.new("ShaderNodeTexNoise")
    n1.inputs["Scale"].default_value = 95.0
    n1.inputs["Detail"].default_value = 10.0
    n1.inputs["Roughness"].default_value = 0.78
    nt.links.new(tc.outputs["Object"], n1.inputs["Vector"])

    # 2. Feine Mehlkruemel (~1.2 mm)
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.inputs["Scale"].default_value = 780.0
    vor.inputs["Randomness"].default_value = 0.96
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])

    # 3. Ultrafeine Puderkoernung (~0.25 mm)
    n2 = nt.nodes.new("ShaderNodeTexNoise")
    n2.inputs["Scale"].default_value = 2800.0
    n2.inputs["Detail"].default_value = 8.0
    n2.inputs["Roughness"].default_value = 0.75
    nt.links.new(tc.outputs["Object"], n2.inputs["Vector"])

    # Leichte natuerliche Farbnuance (tiefere Mulden leicht waermer/schattiger)
    mix_col = nt.nodes.new("ShaderNodeMix")
    mix_col.data_type = "RGBA"
    mix_col.inputs["A"].default_value = rgb_linear((0.915, 0.888, 0.832))
    mix_col.inputs["B"].default_value = rgb_linear((0.968, 0.952, 0.912))
    nt.links.new(n1.outputs["Fac"], mix_col.inputs["Factor"])
    nt.links.new(mix_col.outputs["Result"], bsdf.inputs["Base Color"])

    m1 = nt.nodes.new("ShaderNodeMath")
    m1.operation = "MULTIPLY_ADD"
    m1.inputs[1].default_value = 0.42
    nt.links.new(vor.outputs["Distance"], m1.inputs[0])
    nt.links.new(n1.outputs["Fac"], m1.inputs[2])

    m2 = nt.nodes.new("ShaderNodeMath")
    m2.operation = "MULTIPLY_ADD"
    m2.inputs[1].default_value = 0.35
    nt.links.new(n2.outputs["Fac"], m2.inputs[0])
    nt.links.new(m1.outputs["Value"], m2.inputs[2])

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.92
    bump.inputs["Distance"].default_value = 0.0022
    nt.links.new(m2.outputs["Value"], bump.inputs["Height"])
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
    farbe_srgb: tuple[float, float, float] = (0.85, 0.83, 0.79),
    flaches_mehl: bool = True,
    fuellgrad: float = 1.0,
    name_prefix: str = "Schuessel",
) -> bpy.types.Object:
    """Helle matte Steingut-Schuessel (hebt sich vom dunklen Geraet ab) mit realistischem,
    pudrigem Mehlhuegel inkl. kleiner Abbruchkante und feinem Mehlstaub am Schuesselrand."""
    root = bpy.data.objects.new(name_prefix, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    # Offene, flachere Steingut-Schuessel (oben Ø ~164 mm, unten Ø ~104 mm, Hoehe ~60 mm)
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
    schuessel.data.materials.append(
        mat_keramik(
            f"mat_{name_prefix}",
            farbe_srgb,
            rauheit=0.38,
            mit_mehlstaub_z=(0.060 * s if mit_mehl else None),
        )
    )

    if mit_mehl:
        bm = bmesh.new()
        ringe_n = 44
        seg_n = 112
        # Innenradius bei z=0.034*s ist 0.071*s; r_max=0.0665*s bleibt sicher innerhalb der Wand!
        r_max = 0.0665 * s
        fg = max(0.75, min(1.25, fuellgrad))
        z_rand = ((0.030 if flaches_mehl else 0.036) * fg) * s
        z_gipfel = ((0.044 if flaches_mehl else 0.051) * fg) * s

        # Asymmetrischer, unregelmaessiger Mehlhuegel mit kleiner Abbruchkante auf einer Seite
        # (Gipfel leicht aussermittig bei (-0.010, +0.006), Abbruch bei Winkel ~-0.65 rad)
        cx_g = -0.011 * s
        cy_g = 0.007 * s

        def _mehl_hoehe(x: float, y: float, t: float, a: float) -> float:
            dx = x - cx_g
            dy = y - cy_g
            dist_g = math.hypot(dx, dy) / (r_max * 1.15)
            # Flacher, leicht geschuetteter Kegel statt runder Teigkugel
            huegel = z_rand + (z_gipfel - z_rand) * max(0.0, 1.0 - (dist_g ** 1.15))

            # Kleiner Abbruch / Loefel-Rutschkante auf der vorderen-rechten Seite (a ~ -0.65 rad)
            da = math.atan2(math.sin(a + 0.65), math.cos(a + 0.65))
            sektor = math.exp(-((da / 0.58) ** 2))
            # Scharfe Stufe (Sigmoid) bei t ~ 0.42 -> echter Mehl-Abbruch mit feinem Schatten!
            stufe = 1.0 / (1.0 + math.exp(-(t - 0.38) * 14.0))
            abbruch = -0.0115 * s * sektor * stufe * (1.0 - 0.35 * max(0.0, t - 0.80) / 0.20)

            # Natuerliche pudrige Schuettwellen ohne radiale Sternfalten im Zentrum
            daempf = (t ** 1.35) * (1.0 - (t ** 3.2))
            # Ortsabhaengige sanfte Huegeligkeit (kartesisch -> keine polaren Artefakte im Gipfel!)
            kart = (1.0 - t * t) * s * (
                0.0022 * math.sin(x * 78.0 + 0.6) * math.cos(y * 72.0 - 0.4)
                + 0.0014 * math.sin((x + y) * 140.0 + 1.1)
                + 0.0008 * math.cos((x - y) * 230.0 - 0.7)
            )
            unruhe = daempf * s * (
                0.0022 * math.sin(a * 3.0 + t * 4.0)
                + 0.0012 * math.cos(a * 5.0 - t * 6.5 + 1.2)
            )
            z = huegel + abbruch + kart + unruhe
            # Am aeussersten Rand ganz sanft absinken (sauber an der Innenwand, null Durchdringung)
            if t > 0.88:
                z -= 0.0032 * s * ((t - 0.88) / 0.12)
            return max(0.014 * s, z)

        zentrum = bm.verts.new((0.0, 0.0, _mehl_hoehe(0.0, 0.0, 0.0, 0.0)))
        ringe = []
        for ir in range(1, ringe_n + 1):
            t = ir / ringe_n
            r = r_max * t
            ring = []
            for j in range(seg_n):
                a = 2.0 * math.pi * j / seg_n
                x = r * math.cos(a)
                y = r * math.sin(a)
                z = _mehl_hoehe(x, y, t, a)
                ring.append(bm.verts.new((x, y, z)))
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
        mehl_obj.data.materials.append(mat_mehl(f"mat_{name_prefix}_mehl"))

    return root


def erstelle_mehlstaub(
    zentrum_m: tuple[float, float, float],
    r_innen: float,
    r_aussen: float,
    anzahl: int = 16,
    seed: int = 42,
    name: str = "Mehlstaub",
) -> bpy.types.Object:
    """Feiner, sparsamer pudriger Mehlstaub-Hauch + wenige ultrafeine Puderkoernchen (keine groben Kugeln!)."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    cx, cy, cz = zentrum_m

    # 1. Hauchduenne transparente Puderschicht (wirkt echt gestaeubt, nicht wie weisse Punkte)
    bpy.ops.mesh.primitive_plane_add(size=r_aussen * 2.1, location=(cx, cy, cz + 0.00014))
    ebene = bpy.context.active_object
    ebene.name = f"{name}_Hauch"
    ebene.parent = root

    mat_p, nt, bsdf, _ = _neues_material(f"mat_{name}_hauch")
    bsdf.inputs["Base Color"].default_value = rgb_linear((0.955, 0.935, 0.892))
    bsdf.inputs["Roughness"].default_value = 1.0
    bsdf.inputs["Specular IOR Level"].default_value = 0.02

    tc = nt.nodes.new("ShaderNodeTexCoord")
    # Abstand vom Zentrum (Generated UV 0..1 -> -1..1)
    mp_c = nt.nodes.new("ShaderNodeMapping")
    mp_c.inputs["Location"].default_value = (-0.5, -0.5, 0.0)
    mp_c.inputs["Scale"].default_value = (2.0, 2.0, 1.0)
    nt.links.new(tc.outputs["Generated"], mp_c.inputs["Vector"])

    vlen = nt.nodes.new("ShaderNodeVectorMath")
    vlen.operation = "LENGTH"
    nt.links.new(mp_c.outputs["Vector"], vlen.inputs[0])

    # Ringmaske (ausserhalb des Schuesselbodens sanft ausblendend)
    r_rel_in = min(0.85, r_innen / max(1e-4, r_aussen * 1.05))
    fade_out = nt.nodes.new("ShaderNodeMapRange")
    fade_out.clamp = True
    fade_out.inputs["From Min"].default_value = r_rel_in
    fade_out.inputs["From Max"].default_value = 0.96
    fade_out.inputs["To Min"].default_value = 1.0
    fade_out.inputs["To Max"].default_value = 0.0
    nt.links.new(vlen.outputs["Value"], fade_out.inputs["Value"])

    # Einseitiger Staub-Fleck (nicht symmetrisch rundherum, sondern natuerlich nur an einer Seite verstreut!)
    n_wolke = nt.nodes.new("ShaderNodeTexNoise")
    n_wolke.inputs["Scale"].default_value = 3.2
    n_wolke.inputs["Detail"].default_value = 6.0
    n_wolke.inputs["Roughness"].default_value = 0.72
    nt.links.new(tc.outputs["Generated"], n_wolke.inputs["Vector"])

    ramp_w = nt.nodes.new("ShaderNodeValToRGB")
    ramp_w.color_ramp.elements[0].position = 0.56
    ramp_w.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_w.color_ramp.elements[1].position = 0.80
    ramp_w.color_ramp.elements[1].color = (0.34, 0.34, 0.34, 1.0)
    nt.links.new(n_wolke.outputs["Fac"], ramp_w.inputs["Fac"])

    # Feines Puder-Korn innerhalb des Staubhauchs
    n_puder = nt.nodes.new("ShaderNodeTexNoise")
    n_puder.inputs["Scale"].default_value = 85.0
    n_puder.inputs["Detail"].default_value = 8.0
    n_puder.inputs["Roughness"].default_value = 0.80
    nt.links.new(tc.outputs["Generated"], n_puder.inputs["Vector"])

    ramp_p = nt.nodes.new("ShaderNodeValToRGB")
    ramp_p.color_ramp.elements[0].position = 0.50
    ramp_p.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_p.color_ramp.elements[1].position = 0.78
    ramp_p.color_ramp.elements[1].color = (0.65, 0.65, 0.65, 1.0)
    nt.links.new(n_puder.outputs["Fac"], ramp_p.inputs["Fac"])

    mul_a1 = nt.nodes.new("ShaderNodeMath")
    mul_a1.operation = "MULTIPLY"
    nt.links.new(fade_out.outputs["Result"], mul_a1.inputs[0])
    nt.links.new(ramp_w.outputs["Color"], mul_a1.inputs[1])

    mul_a2 = nt.nodes.new("ShaderNodeMath")
    mul_a2.operation = "MULTIPLY"
    nt.links.new(mul_a1.outputs["Value"], mul_a2.inputs[0])
    nt.links.new(ramp_p.outputs["Color"], mul_a2.inputs[1])

    nt.links.new(mul_a2.outputs["Value"], bsdf.inputs["Alpha"])
    ebene.data.materials.append(mat_p)

    # 2. Nur ganz wenige winzige Mehl-Puderkoernchen (0.25..0.55 mm)
    rng = random.Random(seed)
    bm = bmesh.new()
    winkel_mitte = rng.uniform(-1.1, 0.9)
    for _ in range(max(6, anzahl // 2)):
        a = winkel_mitte + rng.gauss(0.0, 0.65)
        r = rng.uniform(r_innen, r_aussen * 0.92)
        px = cx + r * math.cos(a)
        py = cy + r * math.sin(a)
        rad = rng.uniform(0.00024, 0.00058)
        h = rad * rng.uniform(0.20, 0.38)
        m = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=rad)
        for v in m["verts"]:
            v.co.x *= rng.uniform(0.75, 1.45)
            v.co.y *= rng.uniform(0.75, 1.45)
            v.co.z = max(0.0, (v.co.z + rad) * (h / (2.0 * rad)))
            v.co.x += px
            v.co.y += py
            v.co.z += cz + 0.00004
    for f in bm.faces:
        f.smooth = True
    mesh = bpy.data.meshes.new(f"{name}_Koernchen")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(f"{name}_Koernchen", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat_mehl(f"mat_{name}_korn"))
    obj.parent = root
    return root


def erstelle_zutatenschale(
    ort_m: tuple[float, float, float],
    fuellung: str = "salz",
    schale_srgb: tuple[float, float, float] = (0.84, 0.82, 0.78),
    skalierung: float = 0.48,
    name_prefix: str = "Zutatenschale",
) -> bpy.types.Object:
    """Kleine abgewogene Zutatenschale (fuer Salz, braunen Zucker, Haferflocken oder Oel/Wasser)."""
    root = bpy.data.objects.new(name_prefix, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    s = skalierung
    profil = [
        (0.000 * s, 0.000 * s),
        (0.044 * s, 0.000 * s),
        (0.052 * s, 0.006 * s),
        (0.064 * s, 0.022 * s),
        (0.072 * s, 0.044 * s),
        (0.073 * s, 0.052 * s),
        (0.070 * s, 0.053 * s),
        (0.068 * s, 0.049 * s),
        (0.063 * s, 0.032 * s),
        (0.052 * s, 0.016 * s),
        (0.040 * s, 0.009 * s),
        (0.000 * s, 0.008 * s),
    ]
    schale = _drehkoerper(f"{name_prefix}_Gef", profil, segmente=72)
    schale.parent = root

    if fuellung == "wasser_glas":
        # Klares dickwandiges Glasschaelchen mit Wasser/Oel
        mat_glas, _, bsdf_g, _ = _neues_material(f"mat_{name_prefix}_glas")
        bsdf_g.inputs["Base Color"].default_value = (0.96, 0.98, 0.97, 1.0)
        bsdf_g.inputs["Roughness"].default_value = 0.04
        bsdf_g.inputs["IOR"].default_value = 1.51
        bsdf_g.inputs["Transmission Weight"].default_value = 0.92
        schale.data.materials.append(mat_glas)

        # Fluessigkeit (z. B. Olivenoel goldgruen)
        bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=0.061 * s, depth=0.020 * s, location=(0.0, 0.0, 0.022 * s))
        fl = bpy.context.active_object
        fl.name = f"{name_prefix}_Oel"
        fl.parent = root
        mat_oel, _, bsdf_o, _ = _neues_material(f"mat_{name_prefix}_oel")
        bsdf_o.inputs["Base Color"].default_value = rgb_linear((0.72, 0.62, 0.18))
        bsdf_o.inputs["Roughness"].default_value = 0.02
        bsdf_o.inputs["IOR"].default_value = 1.47
        bsdf_o.inputs["Transmission Weight"].default_value = 0.85
        fl.data.materials.append(mat_oel)
        return root

    schale.data.materials.append(mat_keramik(f"mat_{name_prefix}", schale_srgb, rauheit=0.38))

    # Koernige Fuellung (flacher kleiner Huegel mit Koernung)
    bm = bmesh.new()
    r_max = 0.060 * s
    z_r = 0.029 * s
    z_g = 0.041 * s
    ringe_n, seg_n = 24, 64
    c0 = bm.verts.new((0.0, 0.0, z_g))
    ringe = []
    for ir in range(1, ringe_n + 1):
        t = ir / ringe_n
        r = r_max * t
        ring = []
        for j in range(seg_n):
            a = 2.0 * math.pi * j / seg_n
            z = z_r + (z_g - z_r) * (1.0 - t ** 1.3) + 0.0022 * s * (1.0 - t * t) * math.sin(a * 5.0 + t * 9.0)
            ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z)))
        ringe.append(ring)
    for j in range(seg_n):
        bm.faces.new((c0, ringe[0][j], ringe[0][(j + 1) % seg_n]))
    for r0, r1 in zip(ringe, ringe[1:]):
        for j in range(seg_n):
            jn = (j + 1) % seg_n
            bm.faces.new((r0[j], r1[j], r1[jn], r0[jn]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        f.smooth = True
    fmesh = bpy.data.meshes.new(f"{name_prefix}_Inhalt")
    bm.to_mesh(fmesh)
    bm.free()
    fobj = bpy.data.objects.new(f"{name_prefix}_Inhalt", fmesh)
    bpy.context.collection.objects.link(fobj)
    fobj.parent = root

    mat_f, nt, bsdf_f, _ = _neues_material(f"mat_{name_prefix}_{fuellung}")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    if fuellung == "salz":
        bsdf_f.inputs["Base Color"].default_value = rgb_linear((0.94, 0.94, 0.95))
        bsdf_f.inputs["Roughness"].default_value = 0.42
        bsdf_f.inputs["Specular IOR Level"].default_value = 0.52
        vor.inputs["Scale"].default_value = 1100.0
    elif fuellung == "zucker_braun":
        bsdf_f.inputs["Base Color"].default_value = rgb_linear((0.52, 0.34, 0.18))
        bsdf_f.inputs["Roughness"].default_value = 0.56
        vor.inputs["Scale"].default_value = 950.0
    else:  # hafer / koerner
        bsdf_f.inputs["Base Color"].default_value = rgb_linear((0.76, 0.67, 0.50))
        bsdf_f.inputs["Roughness"].default_value = 0.88
        vor.inputs["Scale"].default_value = 340.0
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.85
    bump.inputs["Distance"].default_value = 0.0018
    nt.links.new(vor.outputs["Distance"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf_f.inputs["Normal"])
    fobj.data.materials.append(mat_f)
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


def _erstelle_stehendes_brett(ort_m: tuple[float, float, float], rot_z_deg: float = -5.0, name: str = "Stehbrett") -> None:
    mat = mat_pbr_polyhaven(
        f"mat_{name}",
        "oak_veneer_01",
        scale=(3.0, 3.0, 3.0),
        rot_deg=(0.0, 0.0, 0.0),
        normal_staerke=0.22,
        rough_mult=1.02,
        color_gain=0.72,
        color_sat=0.74,
    )
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)
    root.rotation_euler = (math.radians(-8.5), 0.0, math.radians(rot_z_deg))
    b = _quader(f"{name}_Platte", -0.095, 0.095, -0.008, 0.008, 0.0, 0.25, mat, bevel_w=0.004)
    b.parent = root
    g = _quader(f"{name}_Griff", -0.019, 0.019, -0.007, 0.007, 0.244, 0.32, mat, bevel_w=0.004)
    g.parent = root


def _erstelle_loeffeltopf(ort_m: tuple[float, float, float], name: str = "Loeffeltopf") -> None:
    """Schlichtes mattes Steingutgefaess mit 3 hoelzernen Kochloeffeln fuer den unscharfen Kuechenhintergrund."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    profil = [
        (0.0, 0.0), (0.044, 0.0), (0.050, 0.014), (0.052, 0.128),
        (0.050, 0.135), (0.044, 0.135), (0.042, 0.122), (0.040, 0.014), (0.0, 0.014),
    ]
    topf = _drehkoerper(f"{name}_Gef", profil, segmente=48)
    topf.parent = root
    topf.data.materials.append(mat_keramik(f"mat_{name}_gef", (0.76, 0.74, 0.70), rauheit=0.44))

    mat_holz = mat_pbr_polyhaven(
        f"mat_{name}_holz",
        "oak_veneer_01",
        scale=(4.0, 4.0, 4.0),
        normal_staerke=0.18,
        rough_mult=1.0,
        color_gain=0.76,
        color_sat=0.76,
    )
    # 3 leicht schraeg stehende Kochloeffel / Pfannenwender
    for i, (dx, dy, rx, ry, rz, laenge) in enumerate([
        (-0.014, 0.006, 9.0, -11.0, 20.0, 0.255),
        (0.012, -0.005, -8.0, 12.0, -35.0, 0.275),
        (0.002, 0.010, -10.0, 4.0, 75.0, 0.235),
    ]):
        bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.0042, depth=laenge, location=(dx, dy, 0.016 + laenge * 0.5))
        st = bpy.context.active_object
        st.name = f"{name}_Stiel_{i}"
        st.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))
        for p in st.data.polygons:
            p.use_smooth = True
        st.data.materials.append(mat_holz)
        st.parent = root

        # Laffe oben am Ende
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=1.0)
        lf = bpy.context.active_object
        lf.name = f"{name}_Kopf_{i}"
        lf.scale = (0.020, 0.006, 0.032) if i != 1 else (0.024, 0.004, 0.036)
        bpy.ops.object.transform_apply(scale=True)
        lf.location = (dx + math.sin(math.radians(ry)) * laenge * 0.52, dy - math.sin(math.radians(rx)) * laenge * 0.52, 0.016 + laenge)
        lf.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))
        for p in lf.data.polygons:
            p.use_smooth = True
        lf.data.materials.append(mat_holz)
        lf.parent = root


def _erstelle_oelflasche(ort_m: tuple[float, float, float], name: str = "Oelflasche") -> None:
    """Dunkle gruenbraune Glas-Oelflasche mit schlichtem Etikett (ohne Text) und Metall-Ausgiesser."""
    root = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(root)
    root.location = Vector(ort_m)

    h, r = 0.235, 0.031
    profil = [
        (0.0, 0.0), (r * 0.92, 0.0), (r, 0.012), (r, 0.145),
        (r * 0.88, 0.168), (r * 0.36, 0.190), (r * 0.35, h), (r * 0.27, h), (0.0, h),
    ]
    flasche = _drehkoerper(f"{name}_Glas", profil, segmente=48)
    flasche.parent = root
    mat_g, _, bsdf_g, _ = _neues_material(f"mat_{name}_glas")
    bsdf_g.inputs["Base Color"].default_value = rgb_linear((0.10, 0.14, 0.06))
    bsdf_g.inputs["Roughness"].default_value = 0.06
    bsdf_g.inputs["IOR"].default_value = 1.52
    bsdf_g.inputs["Transmission Weight"].default_value = 0.72
    bsdf_g.inputs["Coat Weight"].default_value = 0.8
    bsdf_g.inputs["Coat Roughness"].default_value = 0.04
    flasche.data.materials.append(mat_g)

    # Schlichtes mattes cremefarbenes Papieretikett (kein Text, kein Logo)
    bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=r + 0.0005, depth=0.072, location=(0.0, 0.0, 0.082))
    et = bpy.context.active_object
    et.name = f"{name}_Etikett"
    for p in et.data.polygons:
        p.use_smooth = True
    et.data.materials.append(_mat_einfach(f"mat_{name}_etikett", (0.86, 0.84, 0.79), rauheit=0.82))
    et.parent = root

    # Dunkler Korken / Metall-Ausgiesser
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.0095, depth=0.022, location=(0.0, 0.0, h + 0.010))
    kr = bpy.context.active_object
    kr.name = f"{name}_Kappe"
    kr.data.materials.append(_mat_einfach(f"mat_{name}_kappe", (0.12, 0.12, 0.125), rauheit=0.45))
    kr.parent = root

    bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.0032, depth=0.028, location=(0.003, 0.0, h + 0.030))
    aus = bpy.context.active_object
    aus.name = f"{name}_Ausgiesser"
    aus.rotation_euler = (0.0, math.radians(14.0), 0.0)
    aus.data.materials.append(mat_metall(f"mat_{name}_metall", [0.76, 0.77, 0.79], rauheit=0.22, bevel_mm=0.08))
    aus.parent = root


def _erstelle_fliesenspiegel(x0: float, x1: float, y_wand: float, z0: float, z1: float) -> None:
    """Ruhiger moderner Fliesenspiegel aus matten rechteckigen Steingutfliesen (19 x 6,2 cm) mit feiner Fuge."""
    mat_fuge = _mat_einfach("mat_fliese_fuge", (0.64, 0.63, 0.60), rauheit=0.92)
    _quader("Fliesenspiegel_Fuge", x0, x1, y_wand + 0.002, y_wand + 0.022, z0, z1, mat_fuge, bevel_w=0.0)

    # 3 leicht unterschiedliche matte Steingut-Toene fuer natuerliches Handwerksbild (sehr ruhig!)
    fl_mats = [
        _mat_einfach(f"mat_fliese_{k}", col, rauheit=0.42, coat=0.14, coat_rough=0.28)
        for k, col in enumerate(((0.80, 0.785, 0.755), (0.78, 0.765, 0.738), (0.815, 0.80, 0.772)))
    ]

    bm_list = [bmesh.new() for _ in fl_mats]
    rng = random.Random(107)
    fw, fh, fuge = 0.190, 0.062, 0.0024
    dicke = 0.006
    z = z0 + fuge
    reihe = 0
    while z < z1 - 0.005:
        z_top = min(z + fh, z1)
        x_off = (fw * 0.5) if (reihe % 2 == 1) else 0.0
        x = x0 - x_off
        while x < x1:
            xa = max(x0, x + fuge * 0.5)
            xb = min(x1, x + fw - fuge * 0.5)
            if xb - xa > 0.012:
                idx = rng.randrange(len(fl_mats))
                bm = bm_list[idx]
                # Leicht abgefaste Fliese als Box
                v0 = bm.verts.new((xa, y_wand + 0.002, z))
                v1 = bm.verts.new((xb, y_wand + 0.002, z))
                v2 = bm.verts.new((xb, y_wand + 0.002, z_top))
                v3 = bm.verts.new((xa, y_wand + 0.002, z_top))
                ins = 0.0014
                v4 = bm.verts.new((xa + ins, y_wand - dicke, z + ins))
                v5 = bm.verts.new((xb - ins, y_wand - dicke, z + ins))
                v6 = bm.verts.new((xb - ins, y_wand - dicke, z_top - ins))
                v7 = bm.verts.new((xa + ins, y_wand - dicke, z_top - ins))
                bm.faces.new((v4, v5, v6, v7))
                bm.faces.new((v0, v1, v5, v4))
                bm.faces.new((v1, v2, v6, v5))
                bm.faces.new((v2, v3, v7, v6))
                bm.faces.new((v3, v0, v4, v7))
            x += fw
        z += fh + fuge
        reihe += 1

    for k, (bm, mat) in enumerate(zip(bm_list, fl_mats)):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        mesh = bpy.data.meshes.new(f"Fliesenspiegel_{k}")
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(f"Fliesenspiegel_{k}", mesh)
        bpy.context.collection.objects.link(obj)
        obj.data.materials.append(mat)


def erstelle_explosions_hilfslinien(meta: dict, z_geh: float) -> bpy.types.Object:
    """Duenne, helle gestrichelte Hilfslinien entlang der senkrechten Hauptachse (+Z) und der
    schraegen Frontnormalen (+fn), damit die Zuordnung beider Baugruppen sofort klar ist."""
    root = bpy.data.objects.new("ExplosionsHilfslinien", None)
    bpy.context.collection.objects.link(root)

    mat_linie = _mat_einfach("mat_hilfslinie", (0.58, 0.60, 0.64), rauheit=0.85)
    bm = bmesh.new()

    def _gestrichelte_linie(p0: Vector, p1: Vector, strich: float = 0.0085, luecke: float = 0.0055, radius: float = 0.00055):
        v = p1 - p0
        ges = v.length
        if ges < 1e-4:
            return
        d = v.normalized()
        s = 0.0
        while s < ges:
            s_end = min(ges, s + strich)
            seg_len = s_end - s
            if seg_len > 0.001:
                mitte = p0 + d * (s + seg_len * 0.5)
                rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
                rot.translation = mitte
                bmesh.ops.create_cone(
                    bm,
                    cap_ends=True,
                    cap_tris=False,
                    segments=8,
                    radius1=radius,
                    radius2=radius,
                    depth=seg_len,
                    matrix=rot,
                )
            s += strich + luecke

    fn = Vector(meta["geraet"]["front_normale_aussen"]).normalized()
    p_platte = Vector(meta["geraet"]["platte_mitte"]) * MM
    p_disp = Vector(meta["display"]["glas_mitte"]) * MM
    p_knopf = Vector(meta["geraet"]["knopf_mitte_front"]) * MM

    # 1. Senkrechte Achse durch Platten-/Gehaeusemitte (von den Fuessen bis ueber die Platte)
    _gestrichelte_linie(Vector((p_platte.x, p_platte.y, -0.025)), Vector((p_platte.x, p_platte.y, 0.375)))

    # 2. Frontnormale durch die Displaymitte (unterbrochen am Displayglas, damit '248 g' frei bleibt!)
    d_base = p_disp + Vector((0.0, 0.0, z_geh))
    _gestrichelte_linie(d_base + fn * 0.008, d_base + fn * 0.140)
    _gestrichelte_linie(d_base + fn * 0.184, d_base + fn * 0.242)

    # 3. Frontnormale durch die Drehknopfachse (von Drehgeber/Gehaeuse bis zum Drehknopf)
    k_start = p_knopf + Vector((0.0, 0.0, z_geh)) + fn * 0.008
    k_ende = p_knopf + Vector((0.0, 0.0, z_geh)) + fn * 0.312
    _gestrichelte_linie(k_start, k_ende)

    mesh = bpy.data.meshes.new("Hilfslinien_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("Hilfslinien_Mesh", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat_linie)
    obj.parent = root
    return root


def baue_kuechenumgebung() -> None:
    """Moderne, ruhige L-Kueche: realistische matte Kalkstein-Arbeitsplatte, schlichter matter Fliesenspiegel,
    matt-anthrazite grifflose Schraenke, Fenster mit warmem Seiten-Tageslicht und wenigen Requisiten im Bokeh."""
    mat_platte = mat_steinplatte("mat_arbeitsplatte")
    mat_rueckwand = mat_pbr_polyhaven(
        "mat_nische_putz",
        "beige_wall_001",
        scale=(1.2, 1.2, 1.2),
        normal_staerke=0.22,
        rough_mult=1.12,
        color_gain=0.76,
        color_sat=0.32,
    )
    mat_schrank = _mat_einfach("mat_schrank_anthrazit", (0.11, 0.11, 0.115), rauheit=0.50)
    mat_fuge = _mat_einfach("mat_schrank_fuge", (0.022, 0.022, 0.024), rauheit=0.68)
    mat_decke = _mat_einfach("mat_decke", (0.90, 0.89, 0.87), rauheit=0.88)
    mat_kochfeld = _mat_einfach("mat_kochfeld", (0.012, 0.012, 0.014), rauheit=0.025, coat=1.0, coat_rough=0.015)
    mat_kochzone = _mat_einfach("mat_kochzone", (0.38, 0.38, 0.40), rauheit=0.18)
    mat_ofen_glas = _mat_einfach("mat_ofen_glas", (0.014, 0.014, 0.016), rauheit=0.03, coat=1.0, coat_rough=0.018)
    mat_armatur = _mat_einfach("mat_armatur_schwarz", (0.04, 0.04, 0.042), rauheit=0.28, metall=0.85)
    mat_led_warm = _mat_einfach(
        "mat_led_warm", (1.0, 0.88, 0.68), rauheit=0.2, emission_srgb=(1.0, 0.80, 0.50), emission_staerke=9.5
    )

    # 1. Strukturierte matte Kalkstein-Arbeitsplatte (Oberkante exakt z = 0.0)
    _quader("Arbeitsplatte_Haupt", -1.65, 0.92, -0.22, 0.44, -0.038, 0.000, mat_platte, bevel_w=0.0022)
    _quader("Arbeitsplatte_Links", -1.65, -0.98, -1.85, -0.219, -0.038, 0.000, mat_platte, bevel_w=0.0022)

    # 2. Ruhiger matter Keramik-Fliesenspiegel an der Nischenrueckwand (z = 0.0 .. 0.52 m)
    _erstelle_fliesenspiegel(-1.62, 0.92, 0.422, 0.000, 0.520)
    _quader("Nische_Links_Ecke", -1.65, -1.628, -0.35, 0.445, 0.000, 0.522, mat_rueckwand, bevel_w=0.001)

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
    flaechenlicht("LED_Nische_L", (-0.55, 0.35, 0.506), (-0.55, 0.42, 0.14), 7.5, 1.25, 0.03, (1.0, 0.78, 0.48), 105.0)
    flaechenlicht("LED_Nische_R", (0.45, 0.35, 0.506), (0.45, 0.42, 0.14), 7.5, 0.95, 0.03, (1.0, 0.78, 0.48), 105.0)

    # 5. Hochschrank rechts mit Backofen
    _quader("Hochschrank_Korpus", 0.92, 2.15, -0.19, 0.445, -0.88, 1.208, mat_fuge, bevel_w=0.0)
    _quader("Ofen_Auszug", 0.924, 1.516, -0.212, -0.190, -0.82, 0.008, mat_schrank, bevel_w=0.0012)
    _quader("Backofen_Rahmen", 0.926, 1.514, -0.214, -0.190, 0.012, 0.595, mat_ofen_glas, bevel_w=0.002)
    _quader("Backofen_Griff", 0.975, 1.465, -0.246, -0.232, 0.460, 0.476, mat_armatur, bevel_w=0.002)
    _quader("Kuehlschrank_Tuer", 1.524, 2.146, -0.212, -0.190, -0.82, 0.60, mat_schrank, bevel_w=0.0012)

    # 6. Flaechenbuendiges schwarzes Induktionskochfeld rechts im Hintergrund
    _quader("Induktionskochfeld", 0.22, 0.80, -0.10, 0.34, -0.002, 0.0010, mat_kochfeld, bevel_w=0.0008)
    for i, (kx, ky, kr) in enumerate(((0.36, 0.03, 0.075), (0.36, 0.21, 0.065), (0.65, 0.04, 0.085), (0.65, 0.22, 0.065))):
        bpy.ops.mesh.primitive_torus_add(
            major_radius=kr, minor_radius=0.0007, major_segments=48, minor_segments=8, location=(kx, ky, 0.0012)
        )
        kz = bpy.context.active_object
        kz.name = f"Kochzone_{i}"
        kz.scale = (1.0, 1.0, 0.15)
        bpy.ops.object.transform_apply(scale=True)
        kz.data.materials.append(mat_kochzone)

    # 7. Wenige ruhige, einzigartige Kuechen-Requisiten im unscharfen Hintergrund (keine Doppelungen!)
    _erstelle_loeffeltopf((-0.09, 0.315, 0.0), name="Loeffeltopf_Mitte")
    _erstelle_oelflasche((-0.24, 0.335, 0.0), name="Oelflasche_Mitte")
    _erstelle_stehendes_brett((0.06, 0.360, 0.0), rot_z_deg=-6.0, name="Stehbrett_Mitte")
    _erstelle_pflanze((-0.96, 0.29, 0.0), skalierung=1.0, name="EckenPflanze")
    _erstelle_keramik_flasche((-0.82, 0.33, 0.0), hoehe=0.135, radius=0.036, srgb=(0.24, 0.23, 0.22), name="KeramikDose_Links")
    _erstelle_keramik_flasche((-0.73, 0.34, 0.0), hoehe=0.098, radius=0.028, srgb=(0.74, 0.72, 0.68), name="Salztopf_Links")

    # Decke & linke Wand mit echtem Fensterausschnitt als seitliche Lichtquelle
    _quader("KuechenDecke", -2.2, 2.4, -2.8, 0.6, 1.46, 1.50, mat_decke, bevel_w=0.0)
    _quader("Wand_Links_Hinten", -1.68, -1.65, -0.35, 0.50, -0.88, 1.46, mat_rueckwand, bevel_w=0.0)
    _quader("Wand_Links_Unten", -1.68, -1.65, -1.75, -0.35, -0.88, 0.08, mat_rueckwand, bevel_w=0.0)
    _quader("Wand_Links_Oben", -1.68, -1.65, -1.75, -0.35, 1.18, 1.46, mat_rueckwand, bevel_w=0.0)
    _quader("Fenster_Rahmen_U", -1.66, -1.61, -1.75, -0.35, 0.08, 0.13, mat_decke, bevel_w=0.002)

    # 8. Warmes natuerliches Tageslicht von der Seite (Fenster links) mit weichen, klaren Kontaktschatten!
    welt_hdri("lebombo_2k.hdr", staerke=0.09, rotation_z_deg=115.0)

    # Gerichtetes warmes Fenster-Seitenlicht (zeichnet Schatten nach rechts & Kanten auf der Waage)
    flaechenlicht(
        "FensterTageslicht",
        ort_m=(-1.42, -0.58, 0.56),
        ziel_m=(-0.34, 0.04, 0.03),
        leistung_w=20.0,
        groesse_x=0.82,
        groesse_y=0.68,
        farbe=(1.0, 0.96, 0.89),
        spread_deg=66.0,
    )
    # Feines Kantenlicht von schraeg hinten-oben auf das Geraet, damit Graphit & Front nicht absaufen
    flaechenlicht(
        "KuecheRim",
        ort_m=(-0.22, 0.42, 0.46),
        ziel_m=(-0.38, 0.02, 0.04),
        leistung_w=2.4,
        groesse_x=1.20,
        groesse_y=0.10,
        farbe=(1.0, 0.94, 0.85),
        spread_deg=52.0,
    )
    # Sehr sanfte Aufhellung von rechts-vorn (erhaelt die Schattenrichtung von links nach rechts)
    flaechenlicht(
        "KuecheGeraetFill",
        ort_m=(0.55, -0.95, 0.46),
        ziel_m=(-0.38, 0.02, 0.04),
        leistung_w=2.4,
        groesse_x=1.05,
        groesse_y=0.65,
        farbe=(0.95, 0.98, 1.0),
        spread_deg=100.0,
    )


# ---------------------------------------------------------------------------
# Szenen-Definitionen (alle 24 Bilder)
# ---------------------------------------------------------------------------

def richte_szene_ein(args: argparse.Namespace) -> None:
    szene = args.szene
    schema = args.schema
    variante = args.variante
    bild1 = loese_bildschirm_pfad(args.bildschirm)
    bild2 = loese_bildschirm_pfad(args.bildschirm2)

    # --- 1. STUDIO-PRODUKTBILDER (gesamtes Geraet durchgehend scharf: blende=None!) ---
    if szene == "studio-dreiviertel":
        baue_studio(schema, hohlkehle_rot_z=30.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.42, -0.72, 0.44), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=90.0, blende=None)

    elif szene == "studio-vorn":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        # Oberes Streiflicht daempfen, damit die flach gesehene Wiegeplatte von genau vorn satt dunkel bleibt
        strip = bpy.data.objects.get("StudioStripOben")
        if strip is not None and schema == "graphit":
            strip.data.energy = 1.6
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.0, -0.74, 0.32), ziel_m=(0.0, -0.015, 0.030), brennweite_mm=95.0, blende=None)

    elif szene == "studio-seite":
        # Waage um -90 Grad drehen und gerade von vorn fotografieren -> Hohlkehle liegt nahtlos beleuchtet dahinter
        baue_studio(schema, hohlkehle_rot_z=0.0)
        root, _, _ = lade_waage(variante, schema, bild1, emission_staerke=1.30)
        root.rotation_euler = (0.0, 0.0, math.radians(-90.0))
        setze_kamera(ort_m=(-0.005, -1.04, 0.048), ziel_m=(0.0, 0.0, 0.028), brennweite_mm=105.0, blende=None)

    elif szene == "studio-oben":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        lade_waage(variante, schema, bild1, emission_staerke=1.35)
        setze_kamera(ort_m=(0.0, -0.045, 1.24), ziel_m=(0.0, 0.0, 0.030), brennweite_mm=92.0, blende=None)

    elif szene == "studio-hinten-unten":
        baue_studio(schema, hohlkehle_rot_z=33.0)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        h_platte = meta["geraet"]["hoehe"] * MM
        root.rotation_euler = (math.radians(180.0), 0.0, math.radians(32.0))
        root.location = (0.0, 0.0, h_platte)
        flaechenlicht("BodenAkzent", (0.55, -0.58, 0.45), (0.0, 0.0, 0.03), 2.4, 0.55, 0.45, spread_deg=85.0)
        setze_kamera(ort_m=(0.45, -0.68, 0.38), ziel_m=(0.0, 0.005, 0.028), brennweite_mm=90.0, blende=None)

    elif szene == "studio-unten":
        baue_studio(schema, hohlkehle_rot_z=0.0)
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        h_platte = meta["geraet"]["hoehe"] * MM
        root.rotation_euler = (math.radians(180.0), 0.0, 0.0)
        root.location = (0.0, 0.0, h_platte)
        flaechenlicht("UntenStreif", (-0.72, 0.45, 0.52), (0.0, 0.0, 0.05), 4.5, 0.78, 0.45, spread_deg=80.0)
        setze_kamera(ort_m=(0.0, 0.0, 1.28), ziel_m=(0.0, 0.0, 0.056), brennweite_mm=92.0, blende=None)

    # --- 2. NAHAUFNAHMEN (bewusste Schaerfentiefe) ---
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
        baue_studio(schema, hohlkehle_rot_z=38.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        knick_y = meta["geraet"]["knick_y_gespiegelt"] * MM
        deck_z = meta["geraet"]["deck_hoehe"] * MM
        ziel = (0.088, knick_y - 0.010, deck_z - 0.014)
        flaechenlicht("FrontFugeStreif", (0.52, -0.10, 0.42), ziel, 1.8, 0.35, 0.25, spread_deg=70.0)
        setze_kamera(ort_m=(0.270, -0.255, 0.145), ziel_m=ziel, brennweite_mm=105.0, blende=8.0, fokus_punkt_m=ziel)

    elif szene == "nah-fuge-metall":
        # Metallhaube: Trennfuge zum Stirnteil an Deck und Seitenwand, von rechts vorn
        baue_studio(schema, hohlkehle_rot_z=40.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        deck_z = meta["geraet"]["deck_hoehe"] * MM
        trenn_y = -meta["geraet"].get("trennung_y", 39.0) * MM
        ziel = (0.094, trenn_y, deck_z - 0.012)
        flaechenlicht("MetallFugeStreif", (0.50, -0.05, 0.40), ziel, 1.8, 0.35, 0.25, spread_deg=70.0)
        setze_kamera(ort_m=(0.300, -0.215, 0.150), ziel_m=ziel, brennweite_mm=105.0, blende=8.0, fokus_punkt_m=ziel)

    elif szene == "nah-drehknopf":
        baue_studio(schema, hohlkehle_rot_z=35.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.35)
        k_oben = Vector(meta["geraet"]["knopf_oberkante"]) * MM
        k_front = Vector(meta["geraet"]["knopf_mitte_front"]) * MM
        ziel = k_front.lerp(k_oben, 0.42)
        flaechenlicht("KnopfStreif", (0.46, -0.05, 0.26), tuple(ziel), 1.6, 0.28, 0.22, spread_deg=65.0)
        setze_kamera(ort_m=(0.195, -0.270, 0.155), ziel_m=tuple(ziel), brennweite_mm=105.0, blende=7.1, fokus_punkt_m=tuple(ziel))

    elif szene in ("nah-usb-offen", "nah-usb-kabel"):
        baue_studio(schema, hohlkehle_rot_z=180.0)
        _, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.20)
        usb_p = Vector(meta["geraet"]["usb_mitte"]) * MM
        ziel = (usb_p.x, 0.130, usb_p.z)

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

    # --- 3. EXPLOSIONSBILD (quadratisch 2400x2400, formatfuellend, heller Grund, Kantenlicht & Hilfslinien) ---
    elif szene == "explosion":
        baue_studio(schema, fuer_explosion=True)
        _, objekte, meta = lade_waage(variante, schema, bild1, alle_teile=True, emission_staerke=1.45)

        fn = Vector(meta["geraet"]["front_normale_aussen"]).normalized()
        z_geh = 0.215

        versatz: dict[str, Vector] = {
            # Senkrechte Hauptachse (+Z, direkt ueber dem Einbauort)
            "fuesse": Vector((0.0, 0.0, -0.026)),
            "kappen": Vector((0.0, 0.0, -0.014)),
            "m6_fest": Vector((0.0, 0.0, -0.009)),
            "boden": Vector((0.0, 0.0, 0.0)),
            "kabel_zelle": Vector((0.0, 0.0, 0.001)),
            "kabel_akku": Vector((0.0, 0.0, 0.001)),
            "kabel_rueck": Vector((0.0, 0.0, 0.001)),
            "anschlagschraube": Vector((0.0, 0.0, 0.014)),
            "fangbolzen": Vector((0.0, 0.0, 0.015)),
            "fangschraube": Vector((0.0, 0.0, 0.006)),
            "buegel": Vector((0.0, 0.0, 0.024)),
            "zwischenlage": Vector((0.0, 0.0, 0.062)),
            "rueckplatine": Vector((0.0, 0.0, 0.038)),
            "usb_buchse": Vector((0.0, 0.0, 0.038)),
            "akku": Vector((0.0, 0.0, 0.036)),
            "akkupolster": Vector((0.0, 0.0, 0.052)),
            "akkudeckel": Vector((0.0, 0.0, 0.064)),
            "zelle_fest": Vector((0.0, 0.0, 0.080)),
            "zelle_mitte": Vector((0.0, 0.0, 0.080)),
            "zelle_last": Vector((0.0, 0.0, 0.080)),
            "alu_last": Vector((0.0, 0.0, 0.110)),
            "m6_last": Vector((0.0, 0.0, 0.122)),
            "traeger": Vector((0.0, 0.0, 0.136)),
            "gehaeuse": Vector((0.0, 0.0, z_geh)),
            "knickdichtung": Vector((0.0, 0.0, z_geh + 0.029)),
            "kragen": Vector((0.0, 0.0, 0.268)),
            "magnete": Vector((0.0, 0.0, 0.292)),
            "platte": Vector((0.0, 0.0, 0.316)),
            # Frontgruppe exakt entlang der Frontnormalen (+fn) vor ihre Einbaustelle am Gehaeuse gezogen
            "platine": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "bauteile": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "loetseite": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "drehgeber": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "stecker_zelle": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "stecker_rueck": Vector((0.0, 0.0, z_geh)) + fn * 0.070,
            "klemmrahmen": Vector((0.0, 0.0, z_geh)) + fn * 0.118,
            "display": Vector((0.0, 0.0, z_geh)) + fn * 0.162,
            "display_glas": Vector((0.0, 0.0, z_geh)) + fn * 0.162,
            "displaykabel": Vector((0.0, 0.0, z_geh)) + fn * 0.162,
            "dichtband": Vector((0.0, 0.0, z_geh)) + fn * 0.200,
            "front": Vector((0.0, 0.0, z_geh)) + fn * 0.238,
            "achsbund": Vector((0.0, 0.0, z_geh)) + fn * 0.274,
            "drehknopf": Vector((0.0, 0.0, z_geh)) + fn * 0.308,
        }
        for name, obj in objekte.items():
            if name in versatz:
                obj.location += versatz[name]

        erstelle_explosions_hilfslinien(meta, z_geh)

        # Formatfuellend im quadratischen 2400x2400-Format, durchgehend scharf
        setze_kamera(ort_m=(1.18, -1.24, 0.60), ziel_m=(-0.025, -0.068, 0.215), brennweite_mm=90.0, blende=None)

    # --- 4. MARKETINGBILDER IN DER LEBENDIGEN, RUHIGEN MODERNEN KUECHE ---
    elif szene == "kueche-abwiegen":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-16.0))
        root.location = (-0.42, 0.01, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location

        # Helle matte Steingut-Schuessel (starker Kontrast zum dunklen Geraet) + pudriger 320-g-Mehlhuegel mit Abbruch
        erstelle_schuessel_mit_mehl(
            tuple(p_welt), mit_mehl=True, skalierung=0.88, farbe_srgb=(0.86, 0.84, 0.80), flaches_mehl=True, fuellgrad=0.95
        )
        # Sparsame feine Mehlstaeubchen neben der Schuessel auf der Wiegeplatte und der Arbeitsplatte
        erstelle_mehlstaub(tuple(p_welt), r_innen=0.056, r_aussen=0.088, anzahl=32, seed=11, name="Mehlstaub_Platte")
        erstelle_mehlstaub((-0.60, -0.04, 0.0), r_innen=0.008, r_aussen=0.055, anzahl=22, seed=23, name="Mehlstaub_Tisch")

        erstelle_brett((-0.72, 0.09, 0.0), rot_z_deg=7.0, breite=0.20, tiefe=0.15, dicke=0.016)
        erstelle_loeffel((-0.67, 0.04, 0.016), rot_z_deg=-20.0)

        # Nah & plastisch (46 mm f/2.8): Waage + Display + Mehl knackscharf, Fliesenspiegel/Oelflasche/Loeffel im Bokeh!
        setze_kamera(
            ort_m=(-0.58, -0.50, 0.30),
            ziel_m=(-0.34, 0.04, 0.068),
            brennweite_mm=46.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-rezept":
        # Neue Szene "Rezept folgen": Geraet vorn (kochen-ziel-getroffen.png = 498 g Mehl), daneben abgewogene Zutaten in Schaelchen
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.rotation_euler = (0.0, 0.0, math.radians(-14.0))
        root.location = (-0.46, -0.01, 0.0)

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location

        # Helle Steingut-Schuessel mit 498 g Mehl (etwas vollerer, pudriger Huegel mit Abbruch) + sparsame Staeubchen
        erstelle_schuessel_mit_mehl(
            tuple(p_welt), mit_mehl=True, skalierung=0.88, farbe_srgb=(0.86, 0.84, 0.80), flaches_mehl=False, fuellgrad=1.08
        )
        erstelle_mehlstaub(tuple(p_welt), r_innen=0.056, r_aussen=0.088, anzahl=26, seed=31, name="Mehlstaub_Rezept_P")
        erstelle_mehlstaub((-0.26, -0.05, 0.0), r_innen=0.006, r_aussen=0.048, anzahl=18, seed=37, name="Mehlstaub_Rezept_T")

        # Rechts daneben auf der Steinplatte: abgewogene Zutaten in 3 kleinen Schaelchen + Holzlöffel
        erstelle_zutatenschale((-0.17, 0.06, 0.0), fuellung="salz", schale_srgb=(0.24, 0.24, 0.25), skalierung=0.44, name_prefix="Schale_Salz")
        erstelle_zutatenschale((-0.07, 0.14, 0.0), fuellung="zucker_braun", schale_srgb=(0.84, 0.82, 0.78), skalierung=0.52, name_prefix="Schale_Zucker")
        erstelle_zutatenschale((-0.13, -0.06, 0.0), fuellung="wasser_glas", skalierung=0.46, name_prefix="Schale_Oel")
        erstelle_loeffel((-0.25, -0.10, 0.0), rot_z_deg=24.0, name="RezeptLoeffel")

        setze_kamera(
            ort_m=(-0.56, -0.58, 0.30),
            ziel_m=(-0.31, 0.05, 0.064),
            brennweite_mm=46.0,
            blende=2.8,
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
            (-0.08, 0.135, 0.016), mit_mehl=True, skalierung=0.46, farbe_srgb=(0.86, 0.84, 0.80),
            flaches_mehl=False, name_prefix="KleineSchale",
        )
        erstelle_mehlstaub((-0.08, 0.135, 0.016), r_innen=0.036, r_aussen=0.068, anzahl=18, seed=53, name="Mehlstaub_Brett")
        erstelle_loeffel((-0.14, 0.052, 0.016), rot_z_deg=14.0)

        setze_kamera(
            ort_m=(-0.54, -0.52, 0.46),
            ziel_m=(-0.29, 0.04, 0.030),
            brennweite_mm=45.0,
            blende=3.2,
            fokus_punkt_m=tuple(d_welt),
        )

    elif szene == "kueche-beide-farben":
        baue_kuechenumgebung()
        r1, _, _ = lade_waage(variante, "graphit", bild1, emission_staerke=1.55, prefix="waage_graphit")
        r1.location = (-0.45, 0.01, 0.0)
        r1.rotation_euler = (0.0, 0.0, math.radians(-4.0))

        r2, _, _ = lade_waage(variante, "weiss", bild2, emission_staerke=1.55, prefix="waage_weiss")
        r2.location = (-0.17, 0.035, 0.0)
        r2.rotation_euler = (0.0, 0.0, math.radians(-16.0))

        setze_kamera(
            ort_m=(-0.38, -0.78, 0.30),
            ziel_m=(-0.30, 0.04, 0.052),
            brennweite_mm=46.0,
            blende=3.5,
            fokus_punkt_m=(-0.30, -0.04, 0.032),
        )

    elif szene == "kueche-hochformat":
        baue_kuechenumgebung()
        root, _, meta = lade_waage(variante, schema, bild1, emission_staerke=1.55)
        root.location = (-0.44, 0.02, 0.0)
        root.rotation_euler = (0.0, 0.0, math.radians(-16.0))

        rot_m = Euler(root.rotation_euler).to_matrix().to_4x4()
        p_welt = rot_m @ (Vector(meta["geraet"]["platte_mitte"]) * MM) + root.location
        d_welt = rot_m @ (Vector(meta["display"]["glas_mitte"]) * MM) + root.location
        erstelle_schuessel_mit_mehl(
            tuple(p_welt), mit_mehl=True, skalierung=0.86, farbe_srgb=(0.86, 0.84, 0.80), flaches_mehl=True, fuellgrad=0.95
        )
        erstelle_mehlstaub(tuple(p_welt), r_innen=0.055, r_aussen=0.085, anzahl=26, seed=71, name="Mehlstaub_Hoch")

        setze_kamera(
            ort_m=(-0.58, -0.62, 0.31),
            ziel_m=(-0.39, 0.06, 0.155),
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

        setze_kamera(
            ort_m=(0.02, -0.60, 0.24),
            ziel_m=(-0.38, 0.05, 0.075),
            brennweite_mm=46.0,
            blende=2.8,
            fokus_punkt_m=tuple(d_welt),
        )

    else:
        raise ValueError(f"Unbekannte Szene: {szene}")


def main() -> None:
    t0 = time.perf_counter()
    args = parse_args()
    global PLATTE, HAUBE
    PLATTE = args.platte
    HAUBE = args.haube
    breite, hoehe = (int(x) for x in args.aufloesung.lower().split("x"))

    szene_leeren()
    # Physikalisch kalibrierte Belichtung fuer akkurate sRGB-Werte (#3a3a3e, #161618, RAL 9003)
    if args.szene.startswith("kueche-"):
        exposure = -0.30
    elif args.szene == "explosion":
        exposure = -0.32
    elif args.schema == "weiss":
        exposure = -0.18
    else:
        exposure = -0.44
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

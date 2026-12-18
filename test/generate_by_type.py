import argparse
import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SCRIPT_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPT_DIR))

from generate import (  # noqa: E402
    NEURON_COLORS,
    create_collection,
    create_material,
    load_neurons,
)


def parse_arguments():
    parser = argparse.ArgumentParser(
        description=(
            "Genera un file Blender per ogni tipo di neurone: il tipo selezionato "
            "e' colorato, gli altri sono grigi."
        )
    )
    parser.add_argument(
        "--positions",
        type=Path,
        default=ROOT / "data" / "neuron-positions.csv",
        help="CSV con le coordinate dei neuroni.",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=ROOT / "test" / "model" / "neuron_types",
        help="Cartella in cui salvare i file .blend.",
    )
    parser.add_argument("--sphere-radius", type=float, default=0.55)
    parser.add_argument("--label-size", type=float, default=2.5)

    blender_args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    args = parser.parse_args(blender_args)
    if args.sphere_radius <= 0 or args.label_size <= 0:
        parser.error("Raggio delle sfere e dimensione delle etichette devono essere positivi.")
    return args


def clear_scene(scene):
    import bpy

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for collection in list(scene.collection.children):
        scene.collection.children.unlink(collection)
        bpy.data.collections.remove(collection)


def create_type_scene(neurons, selected_type, args):
    import bpy
    from mathutils import Vector

    scene = bpy.context.scene
    clear_scene(scene)

    neuron_collection = create_collection(scene, "Neuroni")
    label_collection = create_collection(scene, "Etichette")
    presentation_collection = create_collection(scene, "Camera e luci")

    selected_color = NEURON_COLORS.get(
        selected_type, (1.0, 0.72, 0.20, 1.0)
    )
    selected_material = create_material(
        f"Tipo evidenziato - {selected_type}", selected_color
    )
    gray_material = create_material(
        "Altri neuroni - grigio", (0.38, 0.40, 0.44, 1.0)
    )
    label_material = create_material(
        "Etichette", (0.96, 0.97, 1.0, 1.0), emission=True
    )

    for name, neuron in neurons.items():
        bpy.ops.mesh.primitive_uv_sphere_add(
            segments=20,
            ring_count=12,
            radius=args.sphere_radius,
            location=neuron["position"],
        )
        sphere = bpy.context.object
        sphere.name = f"Neurone - {name}"
        sphere.data.name = f"Sfera - {name}"
        for polygon in sphere.data.polygons:
            polygon.use_smooth = True
        sphere.data.materials.append(
            selected_material if neuron["type"] == selected_type else gray_material
        )
        for collection in list(sphere.users_collection):
            collection.objects.unlink(sphere)
        neuron_collection.objects.link(sphere)

    coordinates = [Vector(neuron["position"]) for neuron in neurons.values()]
    minimum = Vector(
        tuple(min(point[axis] for point in coordinates) for axis in range(3))
    )
    maximum = Vector(
        tuple(max(point[axis] for point in coordinates) for axis in range(3))
    )
    center = (minimum + maximum) / 2.0
    extent = max(maximum[axis] - minimum[axis] for axis in range(3))

    camera_data = bpy.data.cameras.new("Camera connectoma")
    camera = bpy.data.objects.new("Camera connectoma", camera_data)
    presentation_collection.objects.link(camera)
    camera_direction = Vector((1.0, -0.2, 0.35)).normalized()
    camera.location = center + camera_direction * extent * 1.8
    camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera_data.type = "ORTHO"
    camera_data.ortho_scale = extent * 1.12
    camera_data.clip_end = extent * 6.0
    scene.camera = camera

    for name, neuron in neurons.items():
        text_data = bpy.data.curves.new(f"Etichetta - {name}", type="FONT")
        text_data.body = name
        text_data.size = args.label_size
        text_object = bpy.data.objects.new(f"Etichetta - {name}", text_data)
        label_collection.objects.link(text_object)
        text_object.location = Vector(neuron["position"]) + Vector(
            (args.sphere_radius * 1.2, 0.0, args.sphere_radius * 0.8)
        )
        text_object.rotation_euler = (
            camera.location - text_object.location
        ).to_track_quat("Z", "Y").to_euler()
        text_data.materials.append(label_material)

    if scene.world:
        scene.world.color = (0.025, 0.03, 0.04)

    for name, offset, energy, size in (
        ("Luce principale", Vector((1.0, -1.0, 1.5)), 180000.0, extent * 0.65),
        ("Luce riempimento", Vector((-1.0, 0.5, 0.7)), 90000.0, extent * 0.8),
    ):
        light_data = bpy.data.lights.new(name, type="AREA")
        light_data.energy = energy
        light_data.shape = "DISK"
        light_data.size = size
        light = bpy.data.objects.new(name, light_data)
        presentation_collection.objects.link(light)
        light.location = center + offset * extent
        light.rotation_euler = (center - light.location).to_track_quat("-Z", "Y").to_euler()

    scene.render.resolution_x = 1600
    scene.render.resolution_y = 1000
    scene.render.resolution_percentage = 100
    scene["highlighted_type"] = selected_type
    scene["neurons"] = len(neurons)
    scene["highlighted_neurons"] = sum(
        neuron["type"] == selected_type for neuron in neurons.values()
    )


def output_name(neuron_type):
    slug = re.sub(r"[^a-z0-9]+", "_", neuron_type.lower()).strip("_")
    return f"neurons_{slug}.blend"


def main():
    import bpy

    args = parse_arguments()
    neurons = load_neurons(args.positions)
    if not neurons:
        raise ValueError("Il CSV delle posizioni non contiene neuroni.")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    neuron_types = sorted({neuron["type"] for neuron in neurons.values()})
    for neuron_type in neuron_types:
        create_type_scene(neurons, neuron_type, args)
        output_path = args.output_dir / output_name(neuron_type)
        bpy.ops.wm.save_as_mainfile(filepath=str(output_path.resolve()))
        highlighted = sum(
            neuron["type"] == neuron_type for neuron in neurons.values()
        )
        print(
            f"{output_path.resolve()}: tipo {neuron_type}, "
            f"{highlighted} neuroni evidenziati su {len(neurons)}."
        )


if __name__ == "__main__":
    main()

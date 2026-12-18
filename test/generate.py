import argparse
import csv
import math
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]

NEURON_COLORS = {
    "Interneuron": (0.30, 0.58, 0.95, 1.0),
    "Motor Neuron": (1.0, 0.42, 0.22, 1.0),
    "NeurUnkFunc": (0.68, 0.70, 0.74, 1.0),
    "PolymodalNeuron": (0.70, 0.40, 0.90, 1.0),
    "SensoryNeuron": (0.24, 0.78, 0.48, 1.0),
}


def load_neurons(positions_path):
    neurons = {}
    with positions_path.open("r", newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file)
        required_columns = {"neuron", "type", "x", "y", "z"}
        if not required_columns.issubset(reader.fieldnames or []):
            raise ValueError(f"Colonne mancanti in {positions_path}: {required_columns}")

        for line_number, row in enumerate(reader, start=2):
            name = row["neuron"].strip()
            if not name:
                raise ValueError(f"Nome neurone vuoto alla riga {line_number} di {positions_path}")
            if name in neurons:
                raise ValueError(f"Neurone duplicato {name!r} in {positions_path}")

            try:
                position = (float(row["x"]), float(row["y"]), float(row["z"]))
            except ValueError as error:
                raise ValueError(
                    f"Coordinate non valide per {name!r} alla riga {line_number}"
                ) from error

            neurons[name] = {
                "type": row["type"].strip(),
                "position": position,
            }

    return neurons


def load_graph(positions_path, synapses_path):
    neurons = load_neurons(positions_path)
    synapses = []
    unmapped_synapses = 0
    with synapses_path.open("r", newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file)
        required_columns = {"Source", "Target"}
        if not required_columns.issubset(reader.fieldnames or []):
            raise ValueError(f"Colonne mancanti in {synapses_path}: {required_columns}")

        for row in reader:
            source = row["Source"].strip()
            target = row["Target"].strip()
            if source in neurons and target in neurons:
                synapses.append((source, target))
            else:
                unmapped_synapses += 1

    return neurons, synapses, unmapped_synapses


def parse_arguments():
    parser = argparse.ArgumentParser(
        description="Genera un modello Blender dei neuroni WormBrain e delle loro sinapsi."
    )
    parser.add_argument(
        "--positions",
        type=Path,
        default=ROOT / "data" / "neuron-positions.csv",
        help="CSV con le coordinate dei neuroni.",
    )
    parser.add_argument(
        "--synapses",
        type=Path,
        default=ROOT / "data" / "sinapsi-list.csv",
        help="CSV con le connessioni sinaptiche.",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=ROOT / "test" / "wormbrain_connectome.blend",
        help="Percorso del file .blend da generare.",
    )
    parser.add_argument("--sphere-radius", type=float, default=0.55)
    parser.add_argument("--synapse-radius", type=float, default=0.08)
    parser.add_argument("--label-size", type=float, default=2.5)
    parser.add_argument("--alpha", type=float, default=0.12)

    blender_args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    args = parser.parse_args(blender_args)

    if args.sphere_radius <= 0 or args.synapse_radius <= 0 or args.label_size <= 0:
        parser.error("Raggi e dimensione delle etichette devono essere maggiori di zero.")
    if not 0.0 < args.alpha < 1.0:
        parser.error("--alpha deve essere compreso tra 0 e 1.")
    if args.output.suffix.lower() != ".blend":
        parser.error("--output deve avere estensione .blend.")
    return args


def create_material(name, color, alpha=1.0, emission=False):
    import bpy

    material = bpy.data.materials.new(name)
    material.diffuse_color = (*color[:3], alpha)
    material.use_nodes = True

    shader = material.node_tree.nodes.get("Principled BSDF")
    if shader:
        shader.inputs["Base Color"].default_value = (*color[:3], alpha)
        shader.inputs["Alpha"].default_value = alpha
        if emission:
            emission_color = shader.inputs.get("Emission Color")
            if emission_color:
                emission_color.default_value = (*color[:3], 1.0)
            emission_strength = shader.inputs.get("Emission Strength")
            if emission_strength:
                emission_strength.default_value = 1.2

    if alpha < 1.0:
        if hasattr(material, "surface_render_method"):
            material.surface_render_method = "DITHERED"
        elif hasattr(material, "blend_method"):
            material.blend_method = "BLEND"
    return material


def create_collection(scene, name):
    import bpy

    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    return collection


def move_to_collection(obj, collection):
    for current_collection in list(obj.users_collection):
        current_collection.objects.unlink(obj)
    collection.objects.link(obj)


def append_tube(vertices, faces, points, radius, sides, closed=False):
    from mathutils import Vector

    first_vertex = len(vertices)
    ring_count = len(points)

    for index, point in enumerate(points):
        if closed:
            tangent = points[(index + 1) % ring_count] - points[(index - 1) % ring_count]
        elif index == 0:
            tangent = points[1] - points[0]
        elif index == ring_count - 1:
            tangent = points[-1] - points[-2]
        else:
            tangent = points[index + 1] - points[index - 1]

        tangent.normalize()
        reference = Vector((0.0, 0.0, 1.0))
        if abs(tangent.dot(reference)) > 0.95:
            reference = Vector((0.0, 1.0, 0.0))
        axis_x = tangent.cross(reference).normalized()
        axis_y = tangent.cross(axis_x).normalized()

        for side in range(sides):
            angle = 2.0 * math.pi * side / sides
            vertex = point + radius * (
                math.cos(angle) * axis_x + math.sin(angle) * axis_y
            )
            vertices.append(tuple(vertex))

    segment_count = ring_count if closed else ring_count - 1
    for ring in range(segment_count):
        next_ring = (ring + 1) % ring_count
        for side in range(sides):
            next_side = (side + 1) % sides
            a = first_vertex + ring * sides + side
            b = first_vertex + ring * sides + next_side
            c = first_vertex + next_ring * sides + next_side
            d = first_vertex + next_ring * sides + side
            faces.append((a, b, c, d))

    if not closed:
        start_center = len(vertices)
        vertices.append(tuple(points[0]))
        end_center = len(vertices)
        vertices.append(tuple(points[-1]))
        end_ring = first_vertex + (ring_count - 1) * sides

        for side in range(sides):
            next_side = (side + 1) % sides
            faces.append((start_center, first_vertex + next_side, first_vertex + side))
            faces.append((end_center, end_ring + side, end_ring + next_side))


def build_scene(args, neurons, synapses, unmapped_synapses):
    import bpy
    from mathutils import Vector

    scene = bpy.context.scene
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)

    for collection in list(scene.collection.children):
        scene.collection.children.unlink(collection)
        bpy.data.collections.remove(collection)

    neuron_collection = create_collection(scene, "Neuroni")
    label_collection = create_collection(scene, "Etichette")
    synapse_collection = create_collection(scene, "Sinapsi")
    presentation_collection = create_collection(scene, "Camera e luci")

    neuron_materials = {
        neuron_type: create_material(f"Neurone - {neuron_type}", color)
        for neuron_type, color in NEURON_COLORS.items()
    }
    default_neuron_material = create_material(
        "Neurone - altro", (0.78, 0.78, 0.82, 1.0)
    )
    label_material = create_material(
        "Etichette", (0.96, 0.97, 1.0, 1.0), emission=True
    )
    synapse_material = create_material(
        "Sinapsi grigie trasparenti", (0.62, 0.66, 0.72, 1.0), alpha=args.alpha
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
            neuron_materials.get(neuron["type"], default_neuron_material)
        )
        move_to_collection(sphere, neuron_collection)

    synapse_vertices = []
    synapse_faces = []
    self_connections = 0
    for source, target in synapses:
        start = Vector(neurons[source]["position"])
        end = Vector(neurons[target]["position"])
        if (end - start).length < 1e-6:
            self_connections += 1
            loop_radius = args.sphere_radius * 1.7
            loop_points = [
                start
                + Vector(
                    (
                        loop_radius * math.cos(2.0 * math.pi * step / 16),
                        loop_radius * math.sin(2.0 * math.pi * step / 16),
                        0.0,
                    )
                )
                for step in range(16)
            ]
            append_tube(
                synapse_vertices,
                synapse_faces,
                loop_points,
                args.synapse_radius,
                sides=6,
                closed=True,
            )
        else:
            append_tube(
                synapse_vertices,
                synapse_faces,
                [start, end],
                args.synapse_radius,
                sides=6,
            )

    synapse_mesh = bpy.data.meshes.new("Geometria sinapsi")
    synapse_mesh.from_pydata(synapse_vertices, [], synapse_faces)
    synapse_mesh.update()
    synapse_object = bpy.data.objects.new("Sinapsi neurone-neurone", synapse_mesh)
    synapse_collection.objects.link(synapse_object)
    synapse_mesh.materials.append(synapse_material)

    coordinates = [Vector(neuron["position"]) for neuron in neurons.values()]
    minimum = Vector(
        tuple(min(point[axis] for point in coordinates) for axis in range(3))
    )
    maximum = Vector(
        tuple(max(point[axis] for point in coordinates) for axis in range(3))
    )
    center = (minimum + maximum) / 2.0
    extent = max(maximum[axis] - minimum[axis] for axis in range(3))

    camera_direction = Vector((1.0, -0.2, 0.35)).normalized()
    camera_data = bpy.data.cameras.new("Camera connectoma")
    camera = bpy.data.objects.new("Camera connectoma", camera_data)
    presentation_collection.objects.link(camera)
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
        text_data.extrude = 0.0
        text_object = bpy.data.objects.new(f"Etichetta - {name}", text_data)
        label_collection.objects.link(text_object)
        position = Vector(neuron["position"])
        text_object.location = position + Vector(
            (args.sphere_radius * 1.2, 0.0, args.sphere_radius * 0.8)
        )
        text_object.rotation_euler = (
            camera.location - text_object.location
        ).to_track_quat("Z", "Y").to_euler()
        text_data.materials.append(label_material)

    world = scene.world
    if world:
        world.color = (0.025, 0.03, 0.04)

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
    scene["neurons"] = len(neurons)
    scene["mapped_synapses"] = len(synapses)
    scene["unmapped_synapses"] = unmapped_synapses
    scene["self_connections"] = self_connections
    return self_connections


def main():
    args = parse_arguments()
    neurons, synapses, unmapped_synapses = load_graph(args.positions, args.synapses)
    if not neurons:
        raise ValueError("Il CSV delle posizioni non contiene neuroni.")

    self_connections = build_scene(args, neurons, synapses, unmapped_synapses)
    args.output.parent.mkdir(parents=True, exist_ok=True)

    import bpy

    bpy.ops.wm.save_as_mainfile(filepath=str(args.output.resolve()))
    print(f"Modello salvato in: {args.output.resolve()}")
    print(f"Neuroni con coordinate: {len(neurons)}")
    print(f"Sinapsi neurone-neurone create: {len(synapses)}")
    print(f"Autoconnessioni rappresentate come anelli: {self_connections}")
    if unmapped_synapses:
        print(
            f"Sinapsi non create: {unmapped_synapses}; almeno un estremo non ha "
            "coordinate in neuron-positions.csv."
        )
    return self_connections


if __name__ == "__main__":
    main()
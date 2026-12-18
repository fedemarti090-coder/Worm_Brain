import * as THREE from 'three'

export class World {
    constructor({
        size = 300,
        segments = 48,
        seed = 1837,
        color = 0x35594b
    } = {}) {
        this.size = size;
        this.seed = seed;

        const geometry = new THREE.PlaneGeometry(size, size, segments, segments);
        geometry.rotateX(-Math.PI / 2);

        const position = geometry.attributes.position;
        const colors = [];
        const colorLow = new THREE.Color(color).multiplyScalar(0.72);
        const colorHigh = new THREE.Color(color).lerp(new THREE.Color(0xb7c49c), 0.42);
        const random = this._mulberry32(seed);

        for (let i = 0; i < position.count; i++) {
            const x = position.getX(i);
            const z = position.getZ(i);
            const broad = Math.sin(x * 0.055 + seed) * 1.1;
            const cross = Math.cos(z * 0.075 - seed * 0.37) * 0.8;
            const detail = (random() - 0.5) * 0.9;
            const y = broad + cross + detail;
            position.setY(i, y);

            const normalizedHeight = THREE.MathUtils.clamp((y + 2.5) / 5, 0, 1);
            const vertexColor = colorLow.clone().lerp(colorHigh, normalizedHeight);
            colors.push(vertexColor.r, vertexColor.g, vertexColor.b);
        }

        geometry.setAttribute('color', new THREE.Float32BufferAttribute(colors, 3));
        geometry.computeVertexNormals();

        const material = new THREE.MeshStandardMaterial({
            vertexColors: true,
            roughness: 0.92,
            metalness: 0,
            flatShading: true
        });

        this.mesh = new THREE.Mesh(geometry, material);
        this.mesh.name = 'World';
        this.mesh.receiveShadow = true;
        this._raycaster = new THREE.Raycaster();
        this._rayDirection = new THREE.Vector3(0, -1, 0);
    }

    addTo(scene) {
        scene.add(this.mesh);
        return this.mesh;
    }

    getHeightAt(x, z) {
        this._raycaster.set(
            new THREE.Vector3(x, this.size, z),
            this._rayDirection
        );
        const intersections = this._raycaster.intersectObject(this.mesh, false);
        return intersections.length > 0 ? intersections[0].point.y : 0;
    }

    _mulberry32(seed) {
        let value = seed >>> 0;
        return () => {
            value += 0x6D2B79F5;
            let result = value;
            result = Math.imul(result ^ (result >>> 15), result | 1);
            result ^= result + Math.imul(result ^ (result >>> 7), result | 61);
            return ((result ^ (result >>> 14)) >>> 0) / 4294967296;
        };
    }
}

export class Word extends World {}

export default World;
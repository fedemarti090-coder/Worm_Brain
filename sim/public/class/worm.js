import * as THREE from 'three'

export class Worm {
    constructor(x = 0, y = 7, z = 0, options = {}) {
        this.group = new THREE.Group();
        this.group.name = 'Worm';

        this.segmentCount = options.segmentCount ?? 24;
        this.tubularSegments = options.tubularSegments ?? 72;
        this.radialSegments = options.radialSegments ?? 12;
        this.baseRadius = options.baseRadius ?? 3.2;
        this.segmentLength = options.segmentLength ?? 3.2;
        this.speed = options.speed ?? 1.5;
        this.time = 0;
        this.spine = [];
        this.velocity = new THREE.Vector3(
            options.velocity?.x ?? 0,
            options.velocity?.y ?? 0,
            options.velocity?.z ?? 0
        );
        this.gravity = options.gravity ?? -18;
        this.ground = options.ground ?? null;
        this.restitution = options.restitution ?? 0.12;
        this.groundFriction = options.groundFriction ?? 0.92;
        this.grounded = false;
        this.groundClearance = options.groundClearance ?? 0.15;

        for (let i = 0; i < this.segmentCount; i++) {
            const t = i / (this.segmentCount - 1);
            this.spine.push(new THREE.Vector3(
                (t - 0.5) * this.segmentCount * this.segmentLength,
                Math.sin(t * Math.PI * 2) * 0.8,
                Math.sin(t * Math.PI) * 1.8
            ));
        }

        this._createTube();
        this.group.position.set(x, y, z);
    }

    _createTube() {
        const curve = new THREE.CatmullRomCurve3(this.spine, false, 'catmullrom', 0.5);
        this.geometry = new THREE.TubeGeometry(
            curve,
            this.tubularSegments,
            this.baseRadius,
            this.radialSegments,
            false
        );

        this.geometry.setAttribute(
            'color',
            new THREE.BufferAttribute(new Float32Array(this.geometry.attributes.position.count * 3), 3)
        );
        this.basePosition = this.geometry.attributes.position.array.slice();
        this.baseCurve = new THREE.CatmullRomCurve3(this.spine, false, 'catmullrom', 0.5);

        this.material = new THREE.MeshPhysicalMaterial({
            vertexColors: true,
            transparent: true,
            opacity: 0.82,
            roughness: 0.32,
            metalness: 0.05,
            clearcoat: 0.45,
            clearcoatRoughness: 0.25,
            side: THREE.DoubleSide
        });

        this.mesh = new THREE.Mesh(this.geometry, this.material);
        this.mesh.castShadow = true;
        this.mesh.receiveShadow = true;
        this.group.add(this.mesh);
    }

    addTo(scene) {
        scene.add(this.group);
        return this.group;
    }

    setGround(ground) {
        this.ground = ground;
        return this;
    }

    update(delta = 0.016, ground = this.ground) {
        this.time += delta * this.speed;
        this.ground = ground;

        for (let i = 0; i < this.spine.length; i++) {
            const t = i / (this.spine.length - 1);
            const distance = (t - 0.5) * this.segmentCount * this.segmentLength;
            const targetHeight = Math.sin(t * Math.PI * 2 + this.time) * 0.8;
            const targetZ = Math.sin(t * Math.PI - this.time * 0.7) * 1.8;
            this.spine[i].set(distance, targetHeight, targetZ);
        }

        const curve = new THREE.CatmullRomCurve3(this.spine, false, 'catmullrom', 0.5);
        const position = this.geometry.attributes.position;
        const color = this.geometry.attributes.color;
        const center = new THREE.Vector3();
        const baseCenter = new THREE.Vector3();

        for (let i = 0; i <= this.tubularSegments; i++) {
            const t = i / this.tubularSegments;
            curve.getPointAt(t, center);
            this.baseCurve.getPointAt(t, baseCenter);
            const taper = 0.18 + 0.82 * Math.pow(Math.sin(t * Math.PI), 0.5);

            for (let j = 0; j <= this.radialSegments; j++) {
                const index = i * (this.radialSegments + 1) + j;
                const dataIndex = index * 3;
                const original = new THREE.Vector3(
                    this.basePosition[dataIndex],
                    this.basePosition[dataIndex + 1],
                    this.basePosition[dataIndex + 2]
                );
                const offset = original.sub(baseCenter);
                position.setXYZ(
                    index,
                    center.x + offset.x * taper,
                    center.y + offset.y * taper,
                    center.z + offset.z * taper
                );

                const muscleWave = 0.5 + 0.5 * Math.sin(t * Math.PI * 16 - this.time * 2.4);
                const band = 0.5 + 0.5 * Math.sin(t * Math.PI * 7 + this.time);
                const r = THREE.MathUtils.lerp(0.16, 0.72, muscleWave);
                const g = THREE.MathUtils.lerp(0.50, 0.78, band);
                const b = THREE.MathUtils.lerp(0.22, 0.38, muscleWave * 0.5);
                color.setXYZ(index, r, g, b);
            }
        }

        position.needsUpdate = true;
        color.needsUpdate = true;
        this.geometry.computeVertexNormals();

        if (this.ground) {
            this._applyGroundCollision(delta);
        }
    }

    _applyGroundCollision(delta) {
        this.velocity.y += this.gravity * delta;
        this.group.position.addScaledVector(this.velocity, delta);

        let requiredGroupY = -Infinity;
        for (let i = 0; i < this.spine.length; i++) {
            const t = i / (this.spine.length - 1);
            const point = this.spine[i];
            const worldX = this.group.position.x + point.x;
            const worldZ = this.group.position.z + point.z;
            const groundHeight = this.ground.getHeightAt(worldX, worldZ);
            const taper = 0.18 + 0.82 * Math.pow(Math.sin(t * Math.PI), 0.5);
            const sphereRadius = this.baseRadius * taper;
            const sphereCenterY = this.group.position.y + point.y;
            const penetration = groundHeight + sphereRadius + this.groundClearance - sphereCenterY;

            if (penetration > 0) {
                requiredGroupY = Math.max(requiredGroupY, this.group.position.y + penetration);
            }
        }

        if (requiredGroupY > -Infinity) {
            this.group.position.y = requiredGroupY;
            if (this.velocity.y < 0) {
                this.velocity.y = -this.velocity.y * this.restitution;
                if (Math.abs(this.velocity.y) < 0.35) this.velocity.y = 0;
            }
            this.velocity.x *= Math.pow(this.groundFriction, delta * 60);
            this.velocity.z *= Math.pow(this.groundFriction, delta * 60);
            this.grounded = true;
        } else {
            this.grounded = false;
        }
    }

    dispose() {
        this.geometry.dispose();
        this.material.dispose();
        this.group.traverse((object) => {
            if (object.isMesh && object.geometry !== this.geometry) object.geometry.dispose();
            if (object.isMesh && object.material !== this.material) object.material.dispose();
        });
    }
}

export default Worm;
import * as THREE from 'three';

import Stats from 'three/addons/libs/stats.module.js';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import World from './class/world.js';
import Worm from './class/worm.js';
import NeuralNetwork from './class/neural-network.js';


const scene = new THREE.Scene();
scene.background = new THREE.Color(0x000000);


const camera = new THREE.PerspectiveCamera(
    60,
    window.innerWidth / window.innerHeight,
    0.1,
    1000000
);
camera.position.set(0, 50, 150);


const canvas = document.getElementById('webgl-canvas');
const renderer = new THREE.WebGLRenderer({
    canvas,
    antialias: true,
    powerPreference: 'high-performance'
});

renderer.setSize(window.innerWidth, window.innerHeight);
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;


const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.dampingFactor = 0.05;
controls.target.set(0, 0, 0);
controls.update();


const stats = new Stats();
document.body.appendChild(stats.dom);

const ambientLight = new THREE.AmbientLight(0xffffff, 0.6);
scene.add(ambientLight);

const world = new World();
world.addTo(scene);

const worm = new Worm(0, 6, 0);
worm.addTo(scene);

const networkStatus = document.createElement('div');
networkStatus.id = 'network-status';
networkStatus.textContent = 'Caricamento della rete neurale...';
document.body.appendChild(networkStatus);

let neuralNetwork = null;
let networkAccumulator = 0;
let statusAccumulator = 0;
const networkStep = 0.1;
const clock = new THREE.Clock();

window.electronAPI.loadNeuralData()
    .then(({ neuronPositions, synapses }) => {
        neuralNetwork = new NeuralNetwork(neuronPositions, synapses);
        const summary = neuralNetwork.summary;
        networkStatus.textContent =
            `Rete attiva: ${summary.neurons} neuroni, ${summary.synapses} sinapsi, ` +
            `${summary.sensory} sensori | input ambientale: contatto`;
    })
    .catch((error) => {
        console.error('Caricamento rete neurale non riuscito:', error);
        networkStatus.textContent = `Errore rete neurale: ${error.message}`;
        networkStatus.classList.add('error');
    });

window.addEventListener('resize', () => {
    camera.aspect = window.innerWidth / window.innerHeight;
    camera.updateProjectionMatrix();
    renderer.setSize(window.innerWidth, window.innerHeight);
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
});


function animate() {
    requestAnimationFrame(animate);

    const delta = Math.min(clock.getDelta(), 0.05);
    controls.update();
    worm.update(delta, world);

    if (neuralNetwork) {
        networkAccumulator += delta;
        statusAccumulator += delta;

        while (networkAccumulator >= networkStep) {
            const activity = neuralNetwork.step({
                dt: networkStep,
                externalInputs: worm.getTouchInputs()
            });
            worm.setMotorProfile(neuralNetwork.getMuscleProfile(worm.segmentCount));
            networkAccumulator -= networkStep;

            if (statusAccumulator >= 0.5) {
                networkStatus.textContent =
                    `Rete attiva: ${neuralNetwork.summary.neurons} neuroni, ` +
                    `${neuralNetwork.summary.synapses} sinapsi | input tattili: ${activity.inputs} | ` +
                    `spike: ${activity.spikes} | drive: ${worm.locomotionDrive.toFixed(2)} | muscoli D/V: ` +
                    `${activity.dorsal.toFixed(2)} / ${activity.ventral.toFixed(2)}`;
            }
        }
        if (statusAccumulator >= 0.5) statusAccumulator = 0;
    }

    stats.update();
    renderer.render(scene, camera);
}

animate();
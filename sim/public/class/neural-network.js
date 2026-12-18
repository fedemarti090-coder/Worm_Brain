function parseCsv(text) {
    const lines = text.replace(/^\uFEFF/, '').split(/\r?\n/).filter((line) => line.trim());
    if (lines.length < 2) throw new Error('CSV vuoto o privo di righe dati.');

    const parseLine = (line) => {
        const fields = [];
        let value = '';
        let quoted = false;

        for (let i = 0; i < line.length; i++) {
            const char = line[i];
            if (char === '"') {
                if (quoted && line[i + 1] === '"') {
                    value += '"';
                    i++;
                } else {
                    quoted = !quoted;
                }
            } else if (char === ',' && !quoted) {
                fields.push(value.trim());
                value = '';
            } else {
                value += char;
            }
        }

        if (quoted) throw new Error('Virgolette non bilanciate nel CSV.');
        fields.push(value.trim());
        return fields;
    };

    const headers = parseLine(lines[0]);
    return lines.slice(1).map((line, index) => {
        const values = parseLine(line);
        if (values.length !== headers.length) {
            throw new Error(`Riga CSV ${index + 2}: numero di colonne non valido.`);
        }
        return Object.fromEntries(headers.map((header, i) => [header, values[i]]));
    });
}

function normalizeNeuronId(rawId) {
    const id = rawId.trim().toUpperCase();
    const firstDigit = id.search(/\d/);
    if (firstDigit === -1) return id;

    const prefix = id.slice(0, firstDigit);
    const suffix = id.slice(firstDigit).replace(/^0+(?=\d)/, '');
    return prefix + suffix;
}

function classifyEffector(id) {
    if (id.startsWith('DBWM') || id.startsWith('DWBM')) return 'DORSAL_MUSCLE';
    if (id.startsWith('VBWM') || id.startsWith('VWBM')) return 'VENTRAL_MUSCLE';
    if (id.startsWith('PM') || id.startsWith('MC')) return 'PHARYNX';
    if (id.startsWith('VM')) return 'VULVAL_MUSCLE';
    if (id.startsWith('INT') || id === 'HYP') return 'BODY_OTHER';
    return 'OTHER';
}

function parseNumber(value, label) {
    const number = Number.parseFloat(value);
    if (!Number.isFinite(number)) throw new Error(`Valore numerico non valido per ${label}: "${value}".`);
    return number;
}

export class NeuralNetwork {
    constructor(neuronPositionsCsv, synapsesCsv) {
        const positionRows = parseCsv(neuronPositionsCsv);
        const synapseRows = parseCsv(synapsesCsv);
        this.neurons = [];
        this.neuronIndex = new Map();

        for (const row of positionRows) {
            const id = normalizeNeuronId(row.neuron ?? '');
            if (!id || this.neuronIndex.has(id)) continue;

            const neuron = {
                id,
                type: (row.type ?? '').trim().toUpperCase(),
                x: parseNumber(row.x, `${id}.x`),
                y: parseNumber(row.y, `${id}.y`),
                z: parseNumber(row.z, `${id}.z`),
                potential: 0,
                threshold: 1
            };
            this.neuronIndex.set(id, this.neurons.length);
            this.neurons.push(neuron);
        }

        if (!this.neurons.length) throw new Error('Il CSV non contiene neuroni validi.');

        this.effectors = [];
        this.effectorIndex = new Map();
        this.synapses = [];
        this.skippedSources = 0;

        for (const row of synapseRows) {
            const sourceId = normalizeNeuronId(row.Source ?? '');
            const targetId = normalizeNeuronId(row.Target ?? '');
            const sourceIndex = this.neuronIndex.get(sourceId);
            if (sourceIndex === undefined) {
                this.skippedSources++;
                continue;
            }

            let targetNeuronIndex = this.neuronIndex.get(targetId);
            let targetEffectorIndex = -1;
            if (targetNeuronIndex === undefined) {
                targetNeuronIndex = -1;
                targetEffectorIndex = this.effectorIndex.get(targetId);
                if (targetEffectorIndex === undefined) {
                    targetEffectorIndex = this.effectors.length;
                    this.effectors.push({
                        id: targetId,
                        group: classifyEffector(targetId),
                        activation: 0
                    });
                    this.effectorIndex.set(targetId, targetEffectorIndex);
                }
            }

            this.synapses.push({
                source: sourceIndex,
                targetNeuron: targetNeuronIndex,
                targetEffector: targetEffectorIndex,
                weight: parseNumber(row.Weight, `${sourceId}->${targetId}.Weight`),
                type: (row.Type ?? '').trim().toUpperCase().startsWith('E') ? 'e' : 'c'
            });
        }

        this.sensoryIndices = [];
        for (let i = 0; i < this.neurons.length; i++) {
            if (this.neurons[i].type.includes('SENSORY')) this.sensoryIndices.push(i);
        }

        this.spiked = new Uint8Array(this.neurons.length);
        this.deltaPotential = new Float64Array(this.neurons.length);
        this.stepCount = 0;
        this.lastSpikeCount = 0;
        this.lastDorsal = 0;
        this.lastVentral = 0;
        this.lastInputCount = 0;
    }

    get summary() {
        return {
            neurons: this.neurons.length,
            sensory: this.sensoryIndices.length,
            synapses: this.synapses.length,
            skippedSources: this.skippedSources
        };
    }

    step({
        dt = 0.1,
        leak = 0.35,
        effectorLeak = 0.85,
        weightScale = 0.02,
        externalInputs = {}
    } = {}) {
        const externalCurrent = new Float64Array(this.neurons.length);
        const inputs = externalInputs instanceof Map
            ? externalInputs.entries()
            : Object.entries(externalInputs);
        const sensorySet = new Set(this.sensoryIndices);
        this.lastInputCount = 0;

        for (const [rawId, rawCurrent] of inputs) {
            const id = normalizeNeuronId(rawId);
            const index = this.neuronIndex.get(id);
            if (index === undefined) throw new Error(`Input esterno riferito a un neurone inesistente: ${id}.`);
            if (!sensorySet.has(index)) throw new Error(`Il neurone ${id} non è sensoriale.`);

            const current = Number(rawCurrent);
            if (!Number.isFinite(current)) throw new Error(`Input esterno non numerico per ${id}.`);
            externalCurrent[index] += current;
            if (current !== 0) this.lastInputCount++;
        }

        this.deltaPotential.fill(0);
        this.spiked.fill(0);
        this.lastSpikeCount = 0;

        for (let i = 0; i < this.neurons.length; i++) {
            const neuron = this.neurons[i];
            const delta = (-leak * neuron.potential + externalCurrent[i]) * dt;
            this.deltaPotential[i] += delta;
            if (neuron.potential + delta >= neuron.threshold) {
                this.spiked[i] = 1;
                this.lastSpikeCount++;
            }
        }

        for (const effector of this.effectors) {
            effector.activation = Math.max(0, effector.activation - effectorLeak * effector.activation * dt);
        }

        for (const synapse of this.synapses) {
            const source = this.neurons[synapse.source];
            const weight = synapse.weight * weightScale;
            if (synapse.targetNeuron >= 0) {
                const target = this.neurons[synapse.targetNeuron];
                if (synapse.type === 'e') {
                    const coupling = weight * (source.potential - target.potential) * dt;
                    this.deltaPotential[synapse.targetNeuron] += coupling;
                    this.deltaPotential[synapse.source] -= coupling;
                } else if (this.spiked[synapse.source]) {
                    this.deltaPotential[synapse.targetNeuron] += weight;
                }
            } else if (synapse.targetEffector >= 0) {
                const effector = this.effectors[synapse.targetEffector];
                if (synapse.type === 'c' && this.spiked[synapse.source]) {
                    effector.activation += weight;
                } else if (synapse.type === 'e') {
                    effector.activation += weight * (source.potential - effector.activation) * dt;
                }
            }
        }

        for (let i = 0; i < this.neurons.length; i++) {
            const neuron = this.neurons[i];
            neuron.potential = this.spiked[i]
                ? 0
                : Math.max(-2, neuron.potential + this.deltaPotential[i]);
        }

        let dorsalTotal = 0;
        let dorsalCount = 0;
        let ventralTotal = 0;
        let ventralCount = 0;
        for (const effector of this.effectors) {
            if (effector.group === 'DORSAL_MUSCLE') {
                dorsalTotal += effector.activation;
                dorsalCount++;
            } else if (effector.group === 'VENTRAL_MUSCLE') {
                ventralTotal += effector.activation;
                ventralCount++;
            }
        }
        this.lastDorsal = dorsalCount ? dorsalTotal / dorsalCount : 0;
        this.lastVentral = ventralCount ? ventralTotal / ventralCount : 0;
        this.stepCount++;
        return this.getActivity();
    }

    getActivity() {
        return {
            spikes: this.lastSpikeCount,
            dorsal: this.lastDorsal,
            ventral: this.lastVentral,
            inputs: this.lastInputCount,
            step: this.stepCount
        };
    }

    getMuscleProfile(segmentCount) {
        const dorsal = Array.from({ length: segmentCount }, () => ({ total: 0, count: 0 }));
        const ventral = Array.from({ length: segmentCount }, () => ({ total: 0, count: 0 }));
        const musclePattern = /^(?:DBWM|DWBM|VBWM|VWBM)(?:L|R)?(\d+)$/;

        for (const effector of this.effectors) {
            const match = effector.id.match(musclePattern);
            if (!match) continue;

            const muscleIndex = Number.parseInt(match[1], 10);
            const segment = Math.round(((muscleIndex - 1) / 23) * (segmentCount - 1));
            const profile = effector.group === 'DORSAL_MUSCLE'
                ? dorsal[segment]
                : ventral[segment];
            if (!profile) continue;
            profile.total += effector.activation;
            profile.count++;
        }

        return {
            dorsal: dorsal.map((entry) => entry.count ? entry.total / entry.count : 0),
            ventral: ventral.map((entry) => entry.count ? entry.total / entry.count : 0)
        };
    }
}

export default NeuralNetwork;

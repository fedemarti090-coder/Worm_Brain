#ifndef WORM_BRAIN_NETWORK_HPP
#define WORM_BRAIN_NETWORK_HPP

#include "Primitive.hpp"

#include <cstddef>
#include <vector>

inline void stepNetwork(
    std::vector<Neuron> &neurons,
    std::vector<Effector> &effectors,
    const std::vector<Sinapsi> &synapses,
    const std::vector<float> &extCurrent,
    std::vector<bool> &spiked,
    float dt,
    float leak,
    float effectorLeak,
    float weightScale,
    int &stepSpikes)
{
    const size_t neuronCount = neurons.size();
    std::vector<float> deltaE(neuronCount, 0.0f);
    spiked.assign(neuronCount, false);
    stepSpikes = 0;

    for (size_t i = 0; i < neuronCount; ++i)
    {
        const float ext = i < extCurrent.size() ? extCurrent[i] : 0.0f;
        deltaE[i] += (-leak * neurons[i].e + ext) * dt;
        if (neurons[i].e + deltaE[i] >= neurons[i].soglia)
        {
            spiked[i] = true;
            ++stepSpikes;
        }
    }

    for (auto &effector : effectors)
    {
        effector.activation += (-effectorLeak * effector.activation) * dt;
        if (effector.activation < 0.0f)
        {
            effector.activation = 0.0f;
        }
    }

    for (const auto &synapse : synapses)
    {
        if (synapse.from_idx < 0 ||
            static_cast<size_t>(synapse.from_idx) >= neuronCount)
        {
            continue;
        }

        const size_t source = static_cast<size_t>(synapse.from_idx);
        const float weight = synapse.weight * weightScale;
        if (synapse.to_idx >= 0)
        {
            const size_t target = static_cast<size_t>(synapse.to_idx);
            if (target >= neuronCount)
            {
                continue;
            }

            if (synapse.type == 'e')
            {
                const float coupling = weight * (neurons[source].e - neurons[target].e) * dt;
                deltaE[target] += coupling;
                deltaE[source] -= coupling;
            }
            else if (spiked[source])
            {
                deltaE[target] += weight;
            }
        }
        else if (synapse.to_effector_idx >= 0)
        {
            const size_t target = static_cast<size_t>(synapse.to_effector_idx);
            if (target >= effectors.size())
            {
                continue;
            }

            if (synapse.type == 'c' && spiked[source])
            {
                effectors[target].activation += weight;
            }
            else if (synapse.type == 'e')
            {
                const float coupling = weight *
                    (neurons[source].e - effectors[target].activation) * dt;
                effectors[target].activation += coupling;
            }
        }
    }

    for (size_t i = 0; i < neuronCount; ++i)
    {
        if (spiked[i])
        {
            neurons[i].e = 0.0f;
        }
        else
        {
            neurons[i].e += deltaE[i];
            if (neurons[i].e < -2.0f)
            {
                neurons[i].e = -2.0f;
            }
        }
    }
}

#endif

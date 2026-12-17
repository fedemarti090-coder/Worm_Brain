#include "src/LoadData.hpp"

#include <iostream>
#include <unordered_map>
#include <vector>

void step_network(
    std::vector<Neuron> &neurons,
    std::vector<Effector> &effectors,
    const std::vector<Sinapsi> &synapses,
    const std::vector<float> &ext_current,
    float dt,
    float leak,
    float eff_leak,
    float weight_scale,
    int &step_spikes)
{
    const size_t n_count = neurons.size();
    std::vector<float> delta_e(n_count, 0.0f);
    std::vector<bool> spiked(n_count, false);
    step_spikes = 0;

    for (size_t i = 0; i < n_count; ++i)
    {
        float ext = (i < ext_current.size()) ? ext_current[i] : 0.0f;
        delta_e[i] += (-leak * neurons[i].e + ext) * dt;

        if (neurons[i].e + delta_e[i] >= neurons[i].soglia)
        {
            spiked[i] = true;
            ++step_spikes;
        }
    }

    for (auto &eff : effectors)
    {
        eff.activation += (-eff_leak * eff.activation) * dt;
        if (eff.activation < 0.0f)
        {
            eff.activation = 0.0f;
        }
    }

    for (const auto &syn : synapses)
    {
        if (syn.from_idx < 0)
        {
            continue;
        }
        size_t u = static_cast<size_t>(syn.from_idx);
        if (u >= n_count)
        {
            continue;
        }

        float w = syn.weight * weight_scale;
        if (syn.to_idx >= 0)
        {
            size_t v = static_cast<size_t>(syn.to_idx);
            if (v < n_count)
            {
                if (syn.type == 'e')
                {
                    float diff = neurons[u].e - neurons[v].e;
                    float coupling = w * diff * dt;
                    delta_e[v] += coupling;
                    delta_e[u] -= coupling;
                }
                else if (syn.type == 'c' && spiked[u])
                {
                    delta_e[v] += w;
                }
            }
        }
        else if (syn.to_effector_idx >= 0)
        {
            size_t e_idx = static_cast<size_t>(syn.to_effector_idx);
            if (e_idx < effectors.size())
            {
                if (syn.type == 'c' && spiked[u])
                {
                    effectors[e_idx].activation += w;
                }
                else if (syn.type == 'e')
                {
                    float diff = neurons[u].e - effectors[e_idx].activation;
                    effectors[e_idx].activation += w * diff * dt;
                }
            }
        }
    }

    for (size_t i = 0; i < n_count; ++i)
    {
        if (spiked[i])
        {
            neurons[i].e = 0.0f;
        }
        else
        {
            neurons[i].e += delta_e[i];
            if (neurons[i].e < -2.0f)
            {
                neurons[i].e = -2.0f;
            }
        }
    }
}

int main()
{
    LoadData loader;
    std::unordered_map<std::string, int> idToIndex;
    std::vector<Effector> effectors;
    std::unordered_map<std::string, int> effToIndex;

    std::vector<Neuron> neurons = loader.loadNeuronPos(idToIndex);
    std::vector<Sinapsi> synapses = loader.loadSinapsiListWithEffectors(idToIndex, effectors, effToIndex);
    std::vector<int> sensory = loader.getSensoryIndices(neurons);

    loader.printEffectorSummary(effectors);
    loader.printEffectorsByGroup(effectors, "OTHER_APPARATUS");
    loader.printEffectorsByGroup(effectors, "OTHER");

    const float dt = 0.1f;
    const float leak = 0.25f;
    const float eff_leak = 0.4f;
    const float weight_scale = 0.03f;
    const int steps = 200;

    for (int t = 0; t < steps; ++t)
    {
        std::vector<float> ext(neurons.size(), 0.0f);
        if (t < 80)
        {
            for (int s_idx : sensory)
            {
                ext[static_cast<size_t>(s_idx)] = 3.0f;
            }
        }

        int step_spikes = 0;
        step_network(neurons, effectors, synapses, ext, dt, leak, eff_leak, weight_scale, step_spikes);

        if (t % 40 == 0 || t == steps - 1)
        {
            float dorsal_sum = 0.0f;
            int dorsal_cnt = 0;
            float ventral_sum = 0.0f;
            int ventral_cnt = 0;

            for (const auto &e : effectors)
            {
                if (e.group == "DORSAL_MUSCLE")
                {
                    dorsal_sum += e.activation;
                    ++dorsal_cnt;
                }
                else if (e.group == "VENTRAL_MUSCLE")
                {
                    ventral_sum += e.activation;
                    ++ventral_cnt;
                }
            }

            float dorsal_avg = dorsal_cnt > 0 ? dorsal_sum / dorsal_cnt : 0.0f;
            float ventral_avg = ventral_cnt > 0 ? ventral_sum / ventral_cnt : 0.0f;
            float diff = dorsal_avg - ventral_avg;

            std::cout << "t=" << t
                      << " | spk=" << step_spikes
                      << " | D=" << dorsal_avg
                      << " | V=" << ventral_avg
                      << " | D-V=" << diff << "\n";
        }
    }

    return 0;
}
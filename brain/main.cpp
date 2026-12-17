#include "src/LoadData.hpp"
#include "src/Primitive.hpp"

#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

void step_network(std::vector<Neuron> &neurons, const std::vector<Sinapsi> &synapses, const std::vector<float> &ext_current, float dt, float leak, float weight_scale, int &step_spikes)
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

    for (const auto &syn : synapses)
    {
        if (syn.from_idx < 0 || syn.to_idx < 0)
        {
            continue;
        }
        size_t u = static_cast<size_t>(syn.from_idx);
        size_t v = static_cast<size_t>(syn.to_idx);
        if (u >= n_count || v >= n_count)
        {
            continue;
        }

        float w = syn.weight * weight_scale;
        if (syn.type == 'e')
        {
            float diff = neurons[u].e - neurons[v].e;
            float coupling = w * diff * dt;
            delta_e[v] += coupling;
            delta_e[u] -= coupling;
        }
        else if (syn.type == 'c')
        {
            if (spiked[u])
            {
                delta_e[v] += w;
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

    std::vector<Neuron> neurons = loader.loadNeuronPos(idToIndex);
    std::vector<Sinapsi> synapses = loader.loadSinapsiList(idToIndex);

    if (neurons.empty())
    {
        return 1;
    }

    std::vector<int> stimulated_indices;
    const std::vector<std::string> targets = {"ADEL", "ADER", "ADFL"};
    for (const auto &name : targets)
    {
        auto it = idToIndex.find(LoadData::normalizeNeuronId(name));
        if (it != idToIndex.end())
        {
            stimulated_indices.push_back(it->second);
        }
    }

    const float dt = 0.1f;
    const float leak = 0.25f;
    const float weight_scale = 0.03f;
    const int steps = 300;
    int total_spikes = 0;

    for (int t = 0; t < steps; ++t)
    {
        std::vector<float> ext(neurons.size(), 0.0f);
        if (t < 80)
        {
            for (int idx : stimulated_indices)
            {
                ext[static_cast<size_t>(idx)] = 5.0f;
            }
        }

        int step_spikes = 0;
        step_network(neurons, synapses, ext, dt, leak, weight_scale, step_spikes);
        total_spikes += step_spikes;

        if (t % 20 == 0 || t == steps - 1)
        {
            std::cout << "t=" << t << " | spike in questo step: " << step_spikes << "\n";
        }
    }

    std::cout << "Spike totali su " << steps << " step: " << total_spikes << "\n";
    return 0;
}
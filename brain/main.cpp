#include "src/LoadData.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

void step_network(
    std::vector<Neuron>& neurons,
    std::vector<Effector>& effectors,
    const std::vector<Sinapsi>& synapses,
    const std::vector<float>& ext_current,
    std::vector<bool>& spiked,
    float dt,
    float leak,
    float eff_leak,
    float weight_scale,
    int& step_spikes
) {
    const size_t n_count = neurons.size();
    std::vector<float> delta_e(n_count, 0.0f);
    spiked.assign(n_count, false);
    step_spikes = 0;

    for (size_t i = 0; i < n_count; ++i) {
        float ext = (i < ext_current.size()) ? ext_current[i] : 0.0f;
        delta_e[i] += (-leak * neurons[i].e + ext) * dt;

        if (neurons[i].e + delta_e[i] >= neurons[i].soglia) {
            spiked[i] = true;
            ++step_spikes;
        }
    }

    for (auto& eff : effectors) {
        eff.activation += (-eff_leak * eff.activation) * dt;
        if (eff.activation < 0.0f) {
            eff.activation = 0.0f;
        }
    }

    for (const auto& syn : synapses) {
        if (syn.from_idx < 0) {
            continue;
        }
        size_t u = static_cast<size_t>(syn.from_idx);
        if (u >= n_count) {
            continue;
        }

        float w = syn.weight * weight_scale;
        if (syn.to_idx >= 0) {
            size_t v = static_cast<size_t>(syn.to_idx);
            if (v < n_count) {
                if (syn.type == 'e') {
                    float diff = neurons[u].e - neurons[v].e;
                    float coupling = w * diff * dt;
                    delta_e[v] += coupling;
                    delta_e[u] -= coupling;
                } else if (syn.type == 'c' && spiked[u]) {
                    delta_e[v] += w;
                }
            }
        } else if (syn.to_effector_idx >= 0) {
            size_t e_idx = static_cast<size_t>(syn.to_effector_idx);
            if (e_idx < effectors.size()) {
                if (syn.type == 'c' && spiked[u]) {
                    effectors[e_idx].activation += w;
                } else if (syn.type == 'e') {
                    float diff = neurons[u].e - effectors[e_idx].activation;
                    effectors[e_idx].activation += w * diff * dt;
                }
            }
        }
    }

    for (size_t i = 0; i < n_count; ++i) {
        if (spiked[i]) {
            neurons[i].e = 0.0f;
        } else {
            neurons[i].e += delta_e[i];
            if (neurons[i].e < -2.0f) {
                neurons[i].e = -2.0f;
            }
        }
    }
}

static std::string levelToBox(float val, float maxVal) {
    if (maxVal <= 0.0001f || val <= 0.01f) {
        return "[ ]";
    }
    float ratio = std::clamp(val / maxVal, 0.0f, 1.0f);
    if (ratio < 0.25f) return "[.]";
    if (ratio < 0.60f) return "[+]";
    return "[#]";
}

void renderBoxes(
    int t,
    int step_spikes,
    bool stimulus_on,
    const std::vector<int>& sensory,
    const std::vector<bool>& spiked,
    const std::vector<Effector>& effectors,
    float dorsal_avg,
    float ventral_avg,
    float pharynx_avg
) {
    std::cout << "\n=== step " << t
              << " | stimolo: " << (stimulus_on ? "ON " : "OFF")
              << " | spike rete: " << step_spikes << " ===\n";

    std::cout << "INPUT (sensori): ";
    const size_t max_in_boxes = 20;
    size_t s_total = sensory.size();
    size_t step_s = (s_total > max_in_boxes) ? (s_total / max_in_boxes) : 1;
    if (step_s == 0) step_s = 1;

    for (size_t i = 0; i < s_total && (i / step_s) < max_in_boxes; i += step_s) {
        int n_idx = sensory[i];
        bool fired = (n_idx >= 0 && static_cast<size_t>(n_idx) < spiked.size())
                         ? spiked[static_cast<size_t>(n_idx)]
                         : false;
        std::cout << (fired ? "[#]" : "[ ]") << " ";
    }
    std::cout << "\n";

    const float max_eff = 20.0f;

    std::cout << "DORSAL (D):      ";
    int d_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "DORSAL_MUSCLE") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++d_shown >= 16) break;
        }
    }
    std::cout << " (avg=" << dorsal_avg << ")\n";

    std::cout << "VENTRAL (V):     ";
    int v_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "VENTRAL_MUSCLE") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++v_shown >= 16) break;
        }
    }
    std::cout << " (avg=" << ventral_avg << ")\n";

    std::cout << "PHARYNX (P):     ";
    int p_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "PHARYNX") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++p_shown >= 12) break;
        }
    }
    std::cout << " (avg=" << pharynx_avg << ")\n";
}

int main() {
    LoadData loader;
    std::unordered_map<std::string, int> idToIndex;
    std::vector<Effector> effectors;
    std::unordered_map<std::string, int> effToIndex;

    std::vector<Neuron> neurons = loader.loadNeuronPos(idToIndex);
    std::vector<Sinapsi> synapses = loader.loadSinapsiListWithEffectors(idToIndex, effectors, effToIndex);
    std::vector<int> sensory = loader.getSensoryIndices(neurons);

    if (neurons.empty()) {
        return 1;
    }

    const float dt = 0.1f;
    const float leak = 0.25f;
    const float eff_leak = 0.4f;
    const float weight_scale = 0.03f;
    const int steps = 200;

    std::vector<bool> spiked(neurons.size(), false);

    for (int t = 0; t < steps; ++t) {
        std::vector<float> ext(neurons.size(), 0.0f);

        bool stim_on = ((t % 60) < 30);
        if (stim_on) {
            for (int s_idx : sensory) {
                ext[static_cast<size_t>(s_idx)] = 3.5f;
            }
        }

        int step_spikes = 0;
        step_network(neurons, effectors, synapses, ext, spiked, dt, leak, eff_leak, weight_scale, step_spikes);

        if (t % 15 == 0 || t == steps - 1) {
            float d_sum = 0.0f;
            int d_cnt = 0;
            float v_sum = 0.0f;
            int v_cnt = 0;
            float p_sum = 0.0f;
            int p_cnt = 0;

            for (const auto& e : effectors) {
                if (e.group == "DORSAL_MUSCLE") {
                    d_sum += e.activation;
                    ++d_cnt;
                } else if (e.group == "VENTRAL_MUSCLE") {
                    v_sum += e.activation;
                    ++v_cnt;
                } else if (e.group == "PHARYNX") {
                    p_sum += e.activation;
                    ++p_cnt;
                }
            }

            float d_avg = d_cnt > 0 ? d_sum / static_cast<float>(d_cnt) : 0.0f;
            float v_avg = v_cnt > 0 ? v_sum / static_cast<float>(v_cnt) : 0.0f;
            float p_avg = p_cnt > 0 ? p_sum / static_cast<float>(p_cnt) : 0.0f;

            renderBoxes(t, step_spikes, stim_on, sensory, spiked, effectors, d_avg, v_avg, p_avg);
        }
    }

    return 0;
}
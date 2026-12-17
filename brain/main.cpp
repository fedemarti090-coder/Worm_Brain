#include "src/LoadData.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <conio.h>
#include <iostream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

enum class StimulusMode {
    NONE,
    ALL,
    ANTERIOR,
    PULSE
};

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

static bool isAnteriorSensor(const std::string& id) {
    return id.find("ADF") == 0 ||
           id.find("ADL") == 0 ||
           id.find("AFD") == 0 ||
           id.find("ALM") == 0 ||
           id.find("ASE") == 0 ||
           id.find("ASG") == 0 ||
           id.find("ASH") == 0 ||
           id.find("ASI") == 0 ||
           id.find("ASJ") == 0 ||
           id.find("ASK") == 0 ||
           id.find("AUA") == 0 ||
           id.find("AVG") == 0;
}

static void applyStimulus(
    StimulusMode mode,
    int step_t,
    float intensity,
    const std::vector<Neuron>& neurons,
    const std::vector<int>& sensory,
    std::vector<float>& ext_current,
    bool& active_this_step
) {
    std::fill(ext_current.begin(), ext_current.end(), 0.0f);
    active_this_step = false;

    if (mode == StimulusMode::NONE) {
        return;
    }

    if (mode == StimulusMode::PULSE) {
        // Finestra attiva di 10 step ogni 30 step cosi' e' facile intercettarla
        if ((step_t % 30) >= 10) {
            return;
        }
    }

    for (int s_idx : sensory) {
        if (s_idx < 0 || static_cast<size_t>(s_idx) >= neurons.size()) {
            continue;
        }
        const std::string& id = neurons[static_cast<size_t>(s_idx)].id;
        bool match = false;

        if (mode == StimulusMode::ALL || mode == StimulusMode::PULSE) {
            match = true;
        } else if (mode == StimulusMode::ANTERIOR) {
            match = isAnteriorSensor(id);
        }

        if (match) {
            ext_current[static_cast<size_t>(s_idx)] = intensity;
            active_this_step = true;
        }
    }
}

static const char* modeName(StimulusMode mode) {
    switch (mode) {
        case StimulusMode::NONE:     return "NONE";
        case StimulusMode::ALL:      return "ALL";
        case StimulusMode::ANTERIOR: return "ANTERIOR";
        case StimulusMode::PULSE:    return "PULSE";
    }
    return "NONE";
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

void renderFrame(
    int t,
    int step_spikes,
    StimulusMode mode,
    bool stim_active,
    float intensity,
    const std::vector<int>& sensory,
    const std::vector<bool>& spiked,
    const std::vector<Effector>& effectors,
    float d_avg,
    float v_avg,
    float p_avg
) {
    std::cout << "\n=== step " << t
              << " | mode: " << modeName(mode)
              << " (" << (stim_active ? "ON" : "OFF") << ")"
              << " | int: " << intensity
              << " | spike: " << step_spikes << " ===\n";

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

    const float max_eff = 30.0f;

    std::cout << "DORSAL (D):      ";
    int d_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "DORSAL_MUSCLE") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++d_shown >= 16) break;
        }
    }
    std::cout << " (avg=" << d_avg << ")\n";

    std::cout << "VENTRAL (V):     ";
    int v_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "VENTRAL_MUSCLE") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++v_shown >= 16) break;
        }
    }
    std::cout << " (avg=" << v_avg << ")\n";

    std::cout << "PHARYNX (P):     ";
    int p_shown = 0;
    for (const auto& e : effectors) {
        if (e.group == "PHARYNX") {
            std::cout << levelToBox(e.activation, max_eff) << " ";
            if (++p_shown >= 12) break;
        }
    }
    std::cout << " (avg=" << p_avg << ")\n";

    float dv = d_avg - v_avg;
    std::cout << "CURVA (D-V):     " << dv
              << (dv > 0.2f ? "  --> tira DORSALE" : (dv < -0.2f ? "  --> tira VENTRALE" : "  --> neutro"))
              << "\n";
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
    const float leak = 0.35f;
    const float eff_leak = 0.85f;
    const float weight_scale = 0.02f;

    StimulusMode current_mode = StimulusMode::ALL;
    float stim_intensity = 4.0f;

    std::vector<float> ext(neurons.size(), 0.0f);
    std::vector<bool> spiked(neurons.size(), false);

    std::cout << "Comandi live: [1] NONE  [2] ALL  [3] ANTERIOR  [4] PULSE  [+/-] intensita'  [q] esci\n";

    bool prev_stim_active = false;
    bool running = true;
    int t = 0;

    while (running) {
        while (_kbhit()) {
            int ch = _getch();
            if (ch == '1') {
                current_mode = StimulusMode::NONE;
                std::cout << "\n>> Modalita': NONE\n";
            } else if (ch == '2') {
                current_mode = StimulusMode::ALL;
                std::cout << "\n>> Modalita': ALL\n";
            } else if (ch == '3') {
                current_mode = StimulusMode::ANTERIOR;
                std::cout << "\n>> Modalita': ANTERIOR\n";
            } else if (ch == '4') {
                current_mode = StimulusMode::PULSE;
                std::cout << "\n>> Modalita': PULSE\n";
            } else if (ch == '+' || ch == '=') {
                stim_intensity = std::min(15.0f, stim_intensity + 0.5f);
                std::cout << "\n>> Intensita': " << stim_intensity << "\n";
            } else if (ch == '-' || ch == '_') {
                stim_intensity = std::max(0.0f, stim_intensity - 0.5f);
                std::cout << "\n>> Intensita': " << stim_intensity << "\n";
            } else if (ch == 'q' || ch == 'Q') {
                running = false;
                break;
            }
        }

        if (!running) {
            break;
        }

        bool stim_active = false;
        applyStimulus(current_mode, t, stim_intensity, neurons, sensory, ext, stim_active);

        int step_spikes = 0;
        step_network(neurons, effectors, synapses, ext, spiked, dt, leak, eff_leak, weight_scale, step_spikes);

        bool edge_on = (stim_active && !prev_stim_active);
        if ((t % 10 == 0) || edge_on) {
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

            renderFrame(t, step_spikes, current_mode, stim_active, stim_intensity, sensory, spiked, effectors, d_avg, v_avg, p_avg);
        }

        prev_stim_active = stim_active;
        ++t;
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }

    return 0;
}
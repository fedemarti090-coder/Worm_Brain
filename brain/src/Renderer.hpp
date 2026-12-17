#pragma once

#include "LoadData.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#ifdef WORM_USE_IMPLOT
#include "imgui.h"
#include "implot.h"
#endif

struct RingSeries
{
    int capacity;
    int offset = 0;
    bool full = false;
    std::vector<float> x;
    std::vector<float> y;

    explicit RingSeries(int cap = 1024)
        : capacity(cap > 0 ? cap : 1),
          x(static_cast<size_t>(cap > 0 ? cap : 1), 0.0f),
          y(static_cast<size_t>(cap > 0 ? cap : 1), 0.0f) {}

    void push(float px, float py)
    {
        size_t idx = static_cast<size_t>(offset);
        x[idx] = px;
        y[idx] = py;
        offset = (offset + 1) % capacity;
        if (offset == 0)
        {
            full = true;
        }
    }

    int size() const
    {
        return full ? capacity : offset;
    }

    void copyOrdered(std::vector<float> &out_x, std::vector<float> &out_y) const
    {
        int n = size();
        out_x.resize(static_cast<size_t>(n));
        out_y.resize(static_cast<size_t>(n));
        if (n == 0)
        {
            return;
        }

        if (!full)
        {
            for (int i = 0; i < n; ++i)
            {
                out_x[static_cast<size_t>(i)] = x[static_cast<size_t>(i)];
                out_y[static_cast<size_t>(i)] = y[static_cast<size_t>(i)];
            }
        }
        else
        {
            int first_part = capacity - offset;
            for (int i = 0; i < first_part; ++i)
            {
                out_x[static_cast<size_t>(i)] = x[static_cast<size_t>(offset + i)];
                out_y[static_cast<size_t>(i)] = y[static_cast<size_t>(offset + i)];
            }
            for (int i = 0; i < offset; ++i)
            {
                out_x[static_cast<size_t>(first_part + i)] = x[static_cast<size_t>(i)];
                out_y[static_cast<size_t>(first_part + i)] = y[static_cast<size_t>(i)];
            }
        }
    }
};

class Renderer
{
public:
    explicit Renderer(int history_capacity = 1024)
        : spikes_hist_(history_capacity),
          dorsal_hist_(history_capacity),
          ventral_hist_(history_capacity),
          curve_hist_(history_capacity) {}

    void recordSample(float t, int step_spikes, float d_avg, float v_avg)
    {
        spikes_hist_.push(t, static_cast<float>(step_spikes));
        dorsal_hist_.push(t, d_avg);
        ventral_hist_.push(t, v_avg);
        curve_hist_.push(t, d_avg - v_avg);
    }

#ifdef WORM_USE_IMPLOT
    void drawPlots(
        float current_t,
        float d_avg,
        float v_avg,
        int step_spikes,
        float window_span = 200.0f) const
    {
        if (current_t == 0.0f)
        {
            const ImVec2 display_size = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos(ImVec2(270.0f, 10.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(
                ImVec2(std::max(320.0f, display_size.x - 280.0f),
                       std::max(300.0f, display_size.y - 20.0f)),
                ImGuiCond_Always);
        }
        ImGui::Begin("WormBrain Live Plots");

        float x_max = current_t;
        float x_min = (current_t > window_span) ? (current_t - window_span) : 0.0f;

        std::vector<float> dx, dy, vx, vy;
        dorsal_hist_.copyOrdered(dx, dy);
        ventral_hist_.copyOrdered(vx, vy);

        float muscle_max = 1.0f;
        for (float value : dy)
        {
            muscle_max = std::max(muscle_max, value);
        }
        for (float value : vy)
        {
            muscle_max = std::max(muscle_max, value);
        }
        ImPlot::SetNextAxesLimits(static_cast<double>(x_min), static_cast<double>(x_max),
                                  0.0, static_cast<double>(muscle_max * 1.2f),
                                  ImGuiCond_Always);
        if (ImPlot::BeginPlot("Muscoli (D vs V)", ImVec2(-1.0f, 210.0f)))
        {
            ImPlot::SetupAxes("Step", "Attivazione");
            if (!dx.empty())
            {
                ImPlot::PlotLine("DORSAL (D)", dx.data(), dy.data(), static_cast<int>(dx.size()));
            }
            if (!vx.empty())
            {
                ImPlot::PlotLine("VENTRAL (V)", vx.data(), vy.data(), static_cast<int>(vx.size()));
            }
            ImPlot::EndPlot();
        }

        std::vector<float> cx, cy, sx, sy;
        curve_hist_.copyOrdered(cx, cy);
        spikes_hist_.copyOrdered(sx, sy);

        float activity_limit = 1.0f;
        for (float value : cy)
        {
            activity_limit = std::max(activity_limit, std::abs(value));
        }
        for (float value : sy)
        {
            activity_limit = std::max(activity_limit, std::abs(value));
        }
        activity_limit *= 1.2f;
        ImPlot::SetNextAxesLimits(static_cast<double>(x_min), static_cast<double>(x_max),
                                  -static_cast<double>(activity_limit),
                                  static_cast<double>(activity_limit),
                                  ImGuiCond_Always);
        if (ImPlot::BeginPlot("Curvatura (D - V) & Spike", ImVec2(-1.0f, 210.0f)))
        {
            ImPlot::SetupAxes("Step", "Valore");
            if (!cx.empty())
            {
                ImPlot::PlotLine("D - V", cx.data(), cy.data(), static_cast<int>(cx.size()));
            }
            if (!sx.empty())
            {
                ImPlot::PlotLine("Spikes", sx.data(), sy.data(), static_cast<int>(sx.size()));
            }
            ImPlot::EndPlot();
        }

        drawSegmentedWorm(current_t, d_avg, v_avg, step_spikes);
        ImGui::End();
    }

    void drawConnectome(
        const std::vector<Neuron> &neurons,
        const std::vector<Sinapsi> &synapses,
        const std::vector<bool> &spiked,
        int current_step,
        bool *open)
    {
        if (!connectome_initial_layout_set_)
        {
            const ImVec2 display_size = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos(ImVec2(300.0f, 80.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(
                ImVec2(std::max(640.0f, display_size.x - 320.0f),
                       std::max(420.0f, display_size.y - 100.0f)),
                ImGuiCond_Always);
            connectome_initial_layout_set_ = true;
        }
        if (!ImGui::Begin("Connectoma del verme", open))
        {
            ImGui::End();
            return;
        }

        size_t neural_synapse_count = 0;
        int active_neuron_count = 0;
        for (size_t i = 0; i < neurons.size(); ++i)
        {
            if (i < spiked.size() && spiked[i])
            {
                ++active_neuron_count;
            }
        }
        for (const auto &synapse : synapses)
        {
            if (synapse.from_idx >= 0 && synapse.to_idx >= 0 &&
                static_cast<size_t>(synapse.from_idx) < neurons.size() &&
                static_cast<size_t>(synapse.to_idx) < neurons.size())
            {
                ++neural_synapse_count;
            }
        }

        ImGui::Text("Step: %d | Neuroni: %d | Sinapsi neuronali: %d | Attivi: %d",
                    current_step,
                    static_cast<int>(neurons.size()),
                    static_cast<int>(neural_synapse_count),
                    active_neuron_count);
        ImGui::Checkbox("Solo sinapsi con neuroni attivi", &only_active_connectome_edges_);
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.35f, 0.75f, 0.92f, 1.0f), "Sensoriali");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.95f, 0.62f, 0.34f, 1.0f), "Motori");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.68f, 0.76f, 0.83f, 1.0f), "Interneuroni");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.91f, 0.60f, 0.35f, 1.0f), "Chimiche");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.35f, 0.77f, 0.80f, 1.0f), "Elettriche");

        if (neurons.empty())
        {
            ImGui::TextUnformatted("Nessun neurone caricato.");
            ImGui::End();
            return;
        }

        const ImVec2 canvas_min = ImGui::GetCursorScreenPos();
        const ImVec2 canvas_size = ImGui::GetContentRegionAvail();
        const ImVec2 canvas_max(canvas_min.x + canvas_size.x, canvas_min.y + canvas_size.y);
        ImDrawList *draw_list = ImGui::GetWindowDrawList();
        draw_list->AddRectFilled(canvas_min, canvas_max, IM_COL32(17, 23, 29, 255), 5.0f);
        draw_list->PushClipRect(canvas_min, canvas_max, true);

        float min_longitudinal = neurons.front().y;
        float max_longitudinal = neurons.front().y;
        float min_depth = neurons.front().z + neurons.front().x * 0.08f;
        float max_depth = min_depth;
        for (const auto &neuron : neurons)
        {
            const float depth = neuron.z + neuron.x * 0.08f;
            min_longitudinal = std::min(min_longitudinal, neuron.y);
            max_longitudinal = std::max(max_longitudinal, neuron.y);
            min_depth = std::min(min_depth, depth);
            max_depth = std::max(max_depth, depth);
        }

        const float longitudinal_span = std::max(max_longitudinal - min_longitudinal, 1.0f);
        const float depth_span = std::max(max_depth - min_depth, 1.0f);
        const float margin = 28.0f;
        const float graph_width = std::max(canvas_size.x - margin * 2.0f, 1.0f);
        const float graph_height = std::max(canvas_size.y - margin * 2.0f, 1.0f);
        std::vector<ImVec2> positions;
        positions.reserve(neurons.size());
        for (const auto &neuron : neurons)
        {
            const float depth = neuron.z + neuron.x * 0.08f;
            const float x = canvas_min.x + margin +
                            (neuron.y - min_longitudinal) / longitudinal_span * graph_width;
            const float y = canvas_min.y + margin +
                            (max_depth - depth) / depth_span * graph_height;
            positions.emplace_back(x, y);
        }

        for (int line = 1; line <= 4; ++line)
        {
            const float x = canvas_min.x + canvas_size.x * static_cast<float>(line) / 5.0f;
            draw_list->AddLine(
                ImVec2(x, canvas_min.y + 8.0f),
                ImVec2(x, canvas_max.y - 8.0f),
                IM_COL32(35, 44, 52, 255),
                1.0f);
        }

        for (const auto &synapse : synapses)
        {
            if (synapse.from_idx < 0 || synapse.to_idx < 0 ||
                static_cast<size_t>(synapse.from_idx) >= positions.size() ||
                static_cast<size_t>(synapse.to_idx) >= positions.size())
            {
                continue;
            }

            const size_t source = static_cast<size_t>(synapse.from_idx);
            const size_t target = static_cast<size_t>(synapse.to_idx);
            const bool active = (source < spiked.size() && spiked[source]) ||
                                (target < spiked.size() && spiked[target]);
            if (only_active_connectome_edges_ && !active)
            {
                continue;
            }

            const ImU32 color = synapse.type == 'e'
                                    ? (active ? IM_COL32(77, 218, 222, 220)
                                              : IM_COL32(77, 160, 178, 18))
                                    : (active ? IM_COL32(246, 157, 91, 220)
                                              : IM_COL32(138, 115, 145, 15));
            draw_list->AddLine(positions[source], positions[target], color,
                               active ? 1.2f : 0.6f);
        }

        for (size_t i = 0; i < neurons.size(); ++i)
        {
            const std::string &type = neurons[i].type;
            ImU32 color = IM_COL32(166, 183, 197, 230);
            if (type.find("SENSORY") != std::string::npos)
            {
                color = IM_COL32(89, 190, 232, 255);
            }
            else if (type.find("MOTOR") != std::string::npos)
            {
                color = IM_COL32(242, 157, 92, 255);
            }
            else if (type.find("INTERNEURON") != std::string::npos)
            {
                color = IM_COL32(162, 181, 197, 255);
            }

            const bool active = i < spiked.size() && spiked[i];
            draw_list->AddCircleFilled(
                positions[i],
                active ? 5.0f : 3.3f,
                active ? IM_COL32(255, 225, 112, 255) : color,
                12);
            if (active)
            {
                draw_list->AddCircle(positions[i], 7.0f, IM_COL32(255, 225, 112, 180), 12, 1.2f);
            }
        }

        draw_list->PopClipRect();
        ImGui::InvisibleButton("ConnectomeCanvas", canvas_size);
        if (ImGui::IsItemHovered())
        {
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            size_t nearest = neurons.size();
            float nearest_distance = 100.0f;
            for (size_t i = 0; i < positions.size(); ++i)
            {
                const float dx = mouse.x - positions[i].x;
                const float dy = mouse.y - positions[i].y;
                const float distance = dx * dx + dy * dy;
                if (distance < nearest_distance)
                {
                    nearest = i;
                    nearest_distance = distance;
                }
            }
            if (nearest < neurons.size())
            {
                ImGui::BeginTooltip();
                ImGui::Text("%s", neurons[nearest].id.c_str());
                ImGui::TextUnformatted(neurons[nearest].type.c_str());
                if (nearest < spiked.size() && spiked[nearest])
                {
                    ImGui::TextUnformatted("Spike attivo");
                }
                ImGui::EndTooltip();
            }
        }

        ImGui::End();
    }
#endif

    void renderConsoleBoxes(
        int t,
        int step_spikes,
        const char *mode_label,
        bool stim_active,
        float intensity,
        const std::vector<int> &sensory,
        const std::vector<bool> &spiked,
        const std::vector<Effector> &effectors,
        float d_avg,
        float v_avg,
        float p_avg) const
    {
        std::cout << "\n=== step " << t
                  << " | mode: " << mode_label
                  << " (" << (stim_active ? "ON" : "OFF") << ")"
                  << " | int: " << intensity
                  << " | spike: " << step_spikes << " ===\n";

        std::cout << "INPUT (sensori): ";
        const size_t max_in_boxes = 20;
        size_t s_total = sensory.size();
        size_t step_s = (s_total > max_in_boxes) ? (s_total / max_in_boxes) : 1;
        if (step_s == 0)
            step_s = 1;

        for (size_t i = 0; i < s_total && (i / step_s) < max_in_boxes; i += step_s)
        {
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
        for (const auto &e : effectors)
        {
            if (e.group == "DORSAL_MUSCLE")
            {
                std::cout << levelToBox(e.activation, max_eff) << " ";
                if (++d_shown >= 16)
                    break;
            }
        }
        std::cout << " (avg=" << d_avg << ")\n";

        std::cout << "VENTRAL (V):     ";
        int v_shown = 0;
        for (const auto &e : effectors)
        {
            if (e.group == "VENTRAL_MUSCLE")
            {
                std::cout << levelToBox(e.activation, max_eff) << " ";
                if (++v_shown >= 16)
                    break;
            }
        }
        std::cout << " (avg=" << v_avg << ")\n";

        std::cout << "PHARYNX (P):     ";
        int p_shown = 0;
        for (const auto &e : effectors)
        {
            if (e.group == "PHARYNX")
            {
                std::cout << levelToBox(e.activation, max_eff) << " ";
                if (++p_shown >= 12)
                    break;
            }
        }
        std::cout << " (avg=" << p_avg << ")\n";

        float dv = d_avg - v_avg;
        std::cout << "CURVA (D-V):     " << dv
                  << (dv > 0.2f ? "  --> tira DORSALE" : (dv < -0.2f ? "  --> tira VENTRALE" : "  --> neutro"))
                  << "\n";
    }

private:
#ifdef WORM_USE_IMPLOT
    void drawSegmentedWorm(float current_t, float d_avg, float v_avg, int step_spikes) const
    {
        const float canvas_height = std::max(100.0f, ImGui::GetContentRegionAvail().y);
        ImGui::BeginChild("Verme 2D", ImVec2(-1.0f, canvas_height), true);
        ImGui::TextUnformatted("Verme 2D | muscoli D/V e spike");

        const ImVec2 canvas_min = ImGui::GetCursorScreenPos();
        const ImVec2 canvas_size = ImGui::GetContentRegionAvail();
        const ImVec2 canvas_max(canvas_min.x + canvas_size.x, canvas_min.y + canvas_size.y);
        ImDrawList *draw_list = ImGui::GetWindowDrawList();
        draw_list->AddRectFilled(canvas_min, canvas_max, IM_COL32(19, 25, 30, 255), 5.0f);
        draw_list->PushClipRect(canvas_min, canvas_max, true);

        for (int line = 1; line <= 3; ++line)
        {
            const float y = canvas_min.y + canvas_size.y * static_cast<float>(line) / 4.0f;
            draw_list->AddLine(
                ImVec2(canvas_min.x + 8.0f, y),
                ImVec2(canvas_max.x - 8.0f, y),
                IM_COL32(38, 48, 55, 255),
                1.0f);
        }

        constexpr int segment_count = 20;
        const float segment_length = std::min(
            16.0f, std::max(3.0f, (canvas_size.x - 24.0f) / segment_count));
        const float body_length = segment_length * segment_count;
        const float vertical_budget = std::max(0.0f, canvas_size.y * 0.5f - 18.0f);
        const float max_angle = std::asin(std::clamp(
            vertical_budget / body_length, 0.0f, std::sin(0.30f)));
        const float bend = std::tanh((d_avg - v_avg) * 0.15f);
        const float spike_drive = std::clamp(static_cast<float>(step_spikes) / 60.0f, 0.0f, 1.0f);
        const float activity = std::max(std::abs(bend), spike_drive);
        const float direction = bend < -0.02f ? -1.0f : 1.0f;
        const float amplitude = max_angle * activity;
        const float center_x = canvas_min.x + canvas_size.x * 0.5f - body_length * 0.5f;
        const float center_y = canvas_min.y + canvas_size.y * 0.5f;
        const ImU32 body_color = bend < -0.02f
                                     ? IM_COL32(236, 160, 105, 255)
                                     : IM_COL32(92, 192, 210, 255);

        ImVec2 node(center_x, center_y);
        draw_list->AddText(
            ImVec2(canvas_min.x + 8.0f, canvas_min.y + 4.0f),
            IM_COL32(224, 191, 116, 255),
            "TESTA");
        draw_list->AddCircleFilled(node, 6.0f, IM_COL32(255, 205, 112, 255), 16);

        for (int i = 0; i < segment_count; ++i)
        {
            const float phase = current_t * 0.10f - static_cast<float>(i) * 0.32f;
            const float damping = std::exp(-static_cast<float>(i) * 0.025f);
            const float angle = direction * amplitude * damping * std::sin(phase);
            const ImVec2 next(
                node.x + segment_length * std::cos(angle),
                node.y + segment_length * std::sin(angle));

            draw_list->AddLine(node, next, body_color, 4.0f);
            draw_list->AddCircleFilled(next, 3.5f, IM_COL32(190, 218, 222, 255), 12);
            node = next;
        }

        draw_list->PopClipRect();
        ImGui::Dummy(canvas_size);
        ImGui::EndChild();
    }
#endif

    static std::string levelToBox(float val, float maxVal)
    {
        if (maxVal <= 0.0001f || val <= 0.01f)
        {
            return "[ ]";
        }
        float ratio = std::clamp(val / maxVal, 0.0f, 1.0f);
        if (ratio < 0.25f)
            return "[.]";
        if (ratio < 0.60f)
            return "[+]";
        return "[#]";
    }

    RingSeries spikes_hist_;
    RingSeries dorsal_hist_;
    RingSeries ventral_hist_;
    RingSeries curve_hist_;
    bool only_active_connectome_edges_ = false;
    bool connectome_initial_layout_set_ = false;
};
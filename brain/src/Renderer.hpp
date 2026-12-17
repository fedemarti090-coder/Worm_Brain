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
    void drawPlots(float current_t, float window_span = 200.0f) const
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
        if (ImPlot::BeginPlot("Muscoli (D vs V)", ImVec2(-1.0f, 260.0f)))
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
        if (ImPlot::BeginPlot("Curvatura (D - V) & Spike", ImVec2(-1.0f, 260.0f)))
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
};
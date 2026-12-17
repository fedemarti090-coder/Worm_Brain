#include "src/LoadData.hpp"
#include "src/Network.hpp"
#ifndef WORM_USE_IMPLOT
#define WORM_USE_IMPLOT
#endif
#include "src/Renderer.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include <GLFW/glfw3.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

enum class StimulusMode
{
    NONE,
    ALL,
    ANTERIOR,
    PULSE
};

static bool isAnteriorSensor(const std::string &id)
{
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

static bool applyStimulus(
    StimulusMode mode,
    int step,
    float intensity,
    const std::vector<Neuron> &neurons,
    const std::vector<int> &sensory,
    std::vector<float> &ext)
{
    std::fill(ext.begin(), ext.end(), 0.0f);
    if (mode == StimulusMode::NONE ||
        (mode == StimulusMode::PULSE && step % 30 >= 10))
    {
        return false;
    }

    bool active = false;
    for (int index : sensory)
    {
        if (index < 0 || static_cast<size_t>(index) >= neurons.size())
        {
            continue;
        }

        const bool selected = mode != StimulusMode::ANTERIOR ||
                              isAnteriorSensor(neurons[static_cast<size_t>(index)].id);
        if (selected)
        {
            ext[static_cast<size_t>(index)] = intensity;
            active = true;
        }
    }
    return active;
}

int main()
{
    if (!glfwInit())
    {
        return 1;
    }

    const char *glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow *window = glfwCreateWindow(1280, 800, "WormBrain - ImPlot", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    LoadData loader;
    std::unordered_map<std::string, int> idToIndex;
    std::vector<Effector> effectors;
    std::unordered_map<std::string, int> effToIndex;

    std::vector<Neuron> neurons = loader.loadNeuronPos(idToIndex);
    std::vector<Sinapsi> synapses = loader.loadSinapsiListWithEffectors(idToIndex, effectors, effToIndex);
    std::vector<int> sensory = loader.getSensoryIndices(neurons);

    Renderer renderer(1024);

    std::vector<float> ext(neurons.size(), 0.0f);
    std::vector<bool> spiked(neurons.size(), false);
    const float dt = 0.1f;
    const float leak = 0.35f;
    const float effectorLeak = 0.85f;
    const float weightScale = 0.02f;
    float stim_intensity = 4.0f;
    bool show_connectome = true;
    const char *stimulusModes[] = {"NONE", "ALL", "ANTERIOR", "PULSE"};
    int stim_mode_index = static_cast<int>(StimulusMode::ALL);
    StimulusMode stim_mode = StimulusMode::ALL;
    int t = 0;

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        const bool stim_active = applyStimulus(
            stim_mode, t, stim_intensity, neurons, sensory, ext);

        int step_spikes = 0;
        stepNetwork(neurons, effectors, synapses, ext, spiked,
                    dt, leak, effectorLeak, weightScale, step_spikes);

        float d_avg = 0.0f, v_avg = 0.0f;
        int d_cnt = 0, v_cnt = 0;
        for (const auto &e : effectors)
        {
            if (e.group == "DORSAL_MUSCLE")
            {
                d_avg += e.activation;
                ++d_cnt;
            }
            else if (e.group == "VENTRAL_MUSCLE")
            {
                v_avg += e.activation;
                ++v_cnt;
            }
        }
        if (d_cnt > 0)
            d_avg /= static_cast<float>(d_cnt);
        if (v_cnt > 0)
            v_avg /= static_cast<float>(v_cnt);

        renderer.recordSample(static_cast<float>(t), step_spikes, d_avg, v_avg);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (t == 0)
        {
            ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(250.0f, 175.0f), ImGuiCond_Always);
        }
        ImGui::Begin("Stimoli");
        ImGui::Combo("Modalita'", &stim_mode_index, stimulusModes,
                     IM_ARRAYSIZE(stimulusModes));
        stim_mode = static_cast<StimulusMode>(stim_mode_index);
        ImGui::SliderFloat("Intensita'", &stim_intensity, 0.0f, 15.0f);
        ImGui::Text("Stimolo: %s", stim_active ? "ATTIVO" : "OFF");
        ImGui::Text("Sensori: %d | Spike: %d",
                    static_cast<int>(sensory.size()), step_spikes);
        ImGui::Checkbox("Mostra connectoma", &show_connectome);
        ImGui::End();

        renderer.drawPlots(static_cast<float>(t), d_avg, v_avg, step_spikes);
        if (show_connectome)
        {
            renderer.drawConnectome(neurons, synapses, spiked, t, &show_connectome);
        }

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        ++t;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
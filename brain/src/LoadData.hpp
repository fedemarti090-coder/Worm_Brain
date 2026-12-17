#ifndef WORM_BRAIN_LOAD_DATA_HPP
#define WORM_BRAIN_LOAD_DATA_HPP

#include "primitive.hpp"

#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

class LoadData
{
private:
    std::string neuronPosPath = "./../data/neuron-positions.csv";
    std::string sinapsiListPath = "./../data/sinapsi-list.csv";

    static std::string trimAndUpper(std::string s)
    {
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' ||
                              std::isspace(static_cast<unsigned char>(s.back()))))
        {
            s.pop_back();
        }
        size_t start = 0;
        while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
        {
            ++start;
        }
        s = s.substr(start);
        for (char &c : s)
        {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        return s;
    }

    static std::vector<std::string> splitCsvLine(const std::string &line)
    {
        std::vector<std::string> fields;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            fields.push_back(trimAndUpper(item));
        }
        return fields;
    }

    static std::string classifyEffectorGroup(const std::string &id)
    {
        if (id.find("DBWM") == 0 || id.find("DWBM") == 0)
        {
            return "DORSAL_MUSCLE";
        }
        if (id.find("VBWM") == 0 || id.find("VWBM") == 0)
        {
            return "VENTRAL_MUSCLE";
        }
        if (id.find("PM") == 0 || id.find("MC") == 0)
        {
            return "PHARYNX";
        }
        if (id.find("VM") == 0)
        {
            return "VULVAL_MUSCLE";
        }
        if (id.find("INT") == 0 || id == "HYP")
        {
            return "BODY_OTHER";
        }
        return "OTHER";
    }

public:
    LoadData() = default;

    LoadData(std::string posPath, std::string synPath)
        : neuronPosPath(std::move(posPath)), sinapsiListPath(std::move(synPath)) {}

    static std::string normalizeNeuronId(const std::string &rawId)
    {
        std::string s = trimAndUpper(rawId);
        size_t pos = 0;
        while (pos < s.size() && !std::isdigit(static_cast<unsigned char>(s[pos])))
        {
            ++pos;
        }
        if (pos < s.size())
        {
            std::string prefix = s.substr(0, pos);
            std::string digits = s.substr(pos);
            size_t firstNonZero = 0;
            while (firstNonZero + 1 < digits.size() && digits[firstNonZero] == '0')
            {
                ++firstNonZero;
            }
            return prefix + digits.substr(firstNonZero);
        }
        return s;
    }

    std::vector<Neuron> loadNeuronPos(std::unordered_map<std::string, int> &idToIndex) const
    {
        std::vector<Neuron> neurons;
        idToIndex.clear();

        std::ifstream file(neuronPosPath);
        if (!file.is_open())
        {
            std::cerr << "Errore apertura file posizioni: " << neuronPosPath << "\n";
            return neurons;
        }

        std::string line;
        bool isHeader = true;
        while (std::getline(file, line))
        {
            if (line.empty())
            {
                continue;
            }
            auto cols = splitCsvLine(line);
            if (isHeader)
            {
                isHeader = false;
                if (!cols.empty() && cols[0] == "NEURON")
                {
                    continue;
                }
            }
            if (cols.size() < 5)
            {
                continue;
            }

            std::string normId = normalizeNeuronId(cols[0]);
            if (idToIndex.find(normId) != idToIndex.end())
            {
                continue;
            }

            try
            {
                std::string nType = cols[1];
                float x = std::stof(cols[2]);
                float y = std::stof(cols[3]);
                float z = std::stof(cols[4]);
                int idx = static_cast<int>(neurons.size());
                neurons.emplace_back(normId, nType, x, y, z, 0.0f, 1.0f);
                idToIndex[normId] = idx;
            }
            catch (...)
            {
                continue;
            }
        }
        return neurons;
    }

    std::vector<Sinapsi> loadSinapsiListWithEffectors(
        const std::unordered_map<std::string, int> &idToIndex,
        std::vector<Effector> &effectors,
        std::unordered_map<std::string, int> &effToIndex) const
    {
        std::vector<Sinapsi> synapses;
        effectors.clear();
        effToIndex.clear();

        std::ifstream file(sinapsiListPath);
        if (!file.is_open())
        {
            std::cerr << "Errore apertura file sinapsi: " << sinapsiListPath << "\n";
            return synapses;
        }

        std::string line;
        bool isHeader = true;
        size_t skippedSource = 0;

        while (std::getline(file, line))
        {
            if (line.empty())
            {
                continue;
            }
            auto cols = splitCsvLine(line);
            if (isHeader)
            {
                isHeader = false;
                if (!cols.empty() && cols[0] == "SOURCE")
                {
                    continue;
                }
            }
            if (cols.size() < 4)
            {
                continue;
            }

            std::string srcId = normalizeNeuronId(cols[0]);
            std::string dstId = normalizeNeuronId(cols[1]);

            auto itSrc = idToIndex.find(srcId);
            if (itSrc == idToIndex.end())
            {
                ++skippedSource;
                continue;
            }

            int dstNeuronIdx = -1;
            int dstEffectorIdx = -1;

            auto itDstNeuron = idToIndex.find(dstId);
            if (itDstNeuron != idToIndex.end())
            {
                dstNeuronIdx = itDstNeuron->second;
            }
            else
            {
                auto itEff = effToIndex.find(dstId);
                if (itEff == effToIndex.end())
                {
                    dstEffectorIdx = static_cast<int>(effectors.size());
                    effectors.emplace_back(dstId, classifyEffectorGroup(dstId));
                    effToIndex[dstId] = dstEffectorIdx;
                }
                else
                {
                    dstEffectorIdx = itEff->second;
                }
            }

            try
            {
                float weight = std::stof(cols[2]);
                char synType = 'c';
                if (!cols[3].empty() && cols[3][0] == 'E')
                {
                    synType = 'e';
                }
                synapses.emplace_back(itSrc->second, dstNeuronIdx, dstEffectorIdx, weight, synType);
            }
            catch (...)
            {
                continue;
            }
        }

        if (skippedSource > 0)
        {
            std::cout << "Sinapsi saltate per source non in posizioni: "
                      << skippedSource << "\n";
        }
        return synapses;
    }

    std::vector<int> getSensoryIndices(const std::vector<Neuron> &neurons) const
    {
        std::vector<int> sensory;
        for (size_t i = 0; i < neurons.size(); ++i)
        {
            if (neurons[i].type.find("SENSORY") != std::string::npos)
            {
                sensory.push_back(static_cast<int>(i));
            }
        }
        return sensory;
    }

    void printEffectorSummary(const std::vector<Effector> &effectors) const
    {
        std::unordered_map<std::string, int> counts;
        for (const auto &e : effectors)
        {
            counts[e.group]++;
        }
        std::cout << "Effettori totali: " << effectors.size() << "\n";
        for (const auto &kv : counts)
        {
            std::cout << "  - " << kv.first << ": " << kv.second << "\n";
        }
    }

    void printNeuronPreview(const std::vector<Neuron> &neurons) const
    {
        std::cout << "Neuroni caricati (length): " << neurons.size() << "\n";
        size_t limit = neurons.size() < 5 ? neurons.size() : 5;
        for (size_t i = 0; i < limit; ++i)
        {
            std::cout << "  [" << i << "] id=" << neurons[i].id
                      << " type=" << neurons[i].type
                      << " pos=(" << neurons[i].x << ", "
                      << neurons[i].y << ", " << neurons[i].z << ")\n";
        }
    }

    void printSinapsiPreview(const std::vector<Sinapsi> &synapses) const
    {
        std::cout << "Sinapsi caricate (length): " << synapses.size() << "\n";
        size_t limit = synapses.size() < 5 ? synapses.size() : 5;
        for (size_t i = 0; i < limit; ++i)
        {
            std::cout << "  [" << i << "] " << synapses[i].from_idx
                      << " -> n:" << synapses[i].to_idx
                      << " / eff:" << synapses[i].to_effector_idx
                      << " w=" << synapses[i].weight
                      << " type=" << synapses[i].type << "\n";
        }
    }

    void printEffectorsByGroup(const std::vector<Effector> &effectors, const std::string &targetGroup) const
    {
        std::cout << "Effettori nel gruppo [" << targetGroup << "]:\n";
        int count = 0;
        for (const auto &e : effectors)
        {
            if (e.group == targetGroup)
            {
                std::cout << "  - " << e.id << "\n";
                ++count;
            }
        }
        if (count == 0)
        {
            std::cout << "  (nessuno)\n";
        }
    }
};

#endif
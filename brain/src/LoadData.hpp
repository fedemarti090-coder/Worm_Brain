#ifndef WORM_BRAIN_LOAD_DATA_HPP
#define WORM_BRAIN_LOAD_DATA_HPP

#include "Primitive.hpp"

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
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || std::isspace(static_cast<unsigned char>(s.back()))))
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

public:
    LoadData() = default;

    LoadData(std::string posPath, std::string synPath) : neuronPosPath(std::move(posPath)), sinapsiListPath(std::move(synPath)) {}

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
                float x = std::stof(cols[2]);
                float y = std::stof(cols[3]);
                float z = std::stof(cols[4]);
                int idx = static_cast<int>(neurons.size());
                neurons.emplace_back(normId, x, y, z, 0.0f, 1.0f);
                idToIndex[normId] = idx;
            }
            catch (...)
            {
                continue;
            }
        }
        return neurons;
    }

    std::vector<Sinapsi> loadSinapsiList(const std::unordered_map<std::string, int> &idToIndex) const
    {
        std::vector<Sinapsi> synapses;
        std::ifstream file(sinapsiListPath);
        if (!file.is_open())
        {
            std::cerr << "Errore apertura file sinapsi: " << sinapsiListPath << "\n";
            return synapses;
        }

        std::string line;
        bool isHeader = true;
        size_t skippedUnmapped = 0;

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
            auto itDst = idToIndex.find(dstId);
            if (itSrc == idToIndex.end() || itDst == idToIndex.end())
            {
                ++skippedUnmapped;
                continue;
            }

            try
            {
                float weight = std::stof(cols[2]);
                char synType = 'c';
                if (!cols[3].empty() && cols[3][0] == 'E')
                {
                    synType = 'e';
                }
                synapses.emplace_back(itSrc->second, itDst->second, weight, synType);
            }
            catch (...)
            {
                continue;
            }
        }

        if (skippedUnmapped > 0)
        {
            std::cout << "Sinapsi saltate per entita' non in posizioni: "
                      << skippedUnmapped << "\n";
        }
        return synapses;
    }

    void printNeuronPreview(const std::vector<Neuron> &neurons) const
    {
        std::cout << "Neuroni caricati (length): " << neurons.size() << "\n";
        size_t limit = neurons.size() < 5 ? neurons.size() : 5;
        for (size_t i = 0; i < limit; ++i)
        {
            std::cout << "  [" << i << "] id=" << neurons[i].id << " pos=(" << neurons[i].x << ", " << neurons[i].y << ", " << neurons[i].z << ")\n";
        }
    }

    void printSinapsiPreview(const std::vector<Sinapsi> &synapses) const
    {
        std::cout << "Sinapsi caricate (length): " << synapses.size() << "\n";
        size_t limit = synapses.size() < 5 ? synapses.size() : 5;
        for (size_t i = 0; i < limit; ++i)
        {
            std::cout << "  [" << i << "] " << synapses[i].from_idx << " -> " << synapses[i].to_idx << " w=" << synapses[i].weight << " type=" << synapses[i].type << "\n";
        }
    }
};

#endif
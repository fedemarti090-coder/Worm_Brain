#include <iostream>
#include <vector>
#include <string>

struct Neuron
{
    std::string id;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float e = 0.0f;
    float soglia = 1.0f;

    Neuron(std::string n_id, float nx, float ny, float nz, float ne, float ns) : id(std::move(n_id)), x(nx), y(ny), z(nz), e(ne), soglia(ns) {}
};

struct Sinapsi
{
    int from_idx;
    int to_idx;
    float weight = 0.0f;
    char type = 'c';

    Sinapsi(int src, int dst, float w, char t) : from_idx(src), to_idx(dst), weight(w), type(t) {}
};

int main()
{
    std::vector<Neuron> neurons;
    neurons.emplace_back("N1", 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    neurons.emplace_back("N2", 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    neurons.emplace_back("N3", 0.0f, 1.0f, 0.0f, 0.0f, 1.0f);

    std::vector<Sinapsi> synapses;
    synapses.emplace_back(0, 1, 0.5f, 'e');
    synapses.emplace_back(2, 1, 0.5f, 'e');
    synapses.emplace_back(0, 2, 0.5f, 'e');

    std::cout << "Neuroni: " << neurons.size() << ", Sinapsi: " << synapses.size() << "\n";
    return 0;
}
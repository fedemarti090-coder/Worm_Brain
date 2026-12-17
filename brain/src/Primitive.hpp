#ifndef WORM_BRAIN_PRIMITIVE_HPP
#define WORM_BRAIN_PRIMITIVE_HPP

#include <string>

struct Neuron
{
    std::string id;
    std::string type;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float e = 0.0f;
    float soglia = 1.0f;

    Neuron(std::string n_id, std::string n_type, float nx, float ny, float nz, float ne, float ns)
        : id(std::move(n_id)), type(std::move(n_type)), x(nx), y(ny), z(nz), e(ne), soglia(ns) {}
};

struct Effector
{
    std::string id;
    std::string group;
    float activation = 0.0f;

    Effector(std::string e_id, std::string e_group)
        : id(std::move(e_id)), group(std::move(e_group)), activation(0.0f) {}
};

struct Sinapsi
{
    int from_idx;
    int to_idx;
    int to_effector_idx;
    float weight = 0.0f;
    char type = 'c';

    Sinapsi(int src, int dst_neuron, int dst_effector, float w, char t)
        : from_idx(src), to_idx(dst_neuron), to_effector_idx(dst_effector), weight(w), type(t) {}
};

#endif
#ifndef MODELLISTENER_HPP
#define MODELLISTENER_HPP

#include <gui/model/Model.hpp>

class ModelListener
{
public:
    ModelListener() : model(0) {}

    virtual ~ModelListener() {}

    void bind(Model* m)
    {
        model = m;
    }

    virtual void pcStatsUpdated(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss) {}
    virtual void pcLinkChanged(bool alive) {}
    virtual void ledsChanged(uint8_t mask) {}
protected:
    Model* model;
};

#endif // MODELLISTENER_HPP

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

    /* step: 0, or +1 / -1 when a single frame step was just requested */
    virtual void transportChanged(uint8_t /*transport*/, int8_t /*step*/) {}
    virtual void controlsChanged(int16_t /*framing*/, uint16_t /*exposure*/) {}
    virtual void inputsChanged(uint8_t /*present*/) {}
    virtual void machineLinkChanged(bool /*alive*/) {}
    virtual void tensionChanged(bool /*on*/) {}
    virtual void lampChanged(bool /*on*/) {}
    virtual void fpsSetChanged(uint8_t /*fps*/) {}
    virtual void transportBlocked(uint8_t /*reason*/) {}
    virtual void telemetryUpdated(int32_t /*frame*/, uint16_t /*fpsX100*/, uint16_t /*flags*/, uint8_t /*machineTransport*/) {}

protected:
    Model* model;
};

#endif // MODELLISTENER_HPP

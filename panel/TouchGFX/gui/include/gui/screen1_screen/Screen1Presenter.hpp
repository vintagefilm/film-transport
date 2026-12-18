#ifndef SCREEN1PRESENTER_HPP
#define SCREEN1PRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class Screen1View;

class Screen1Presenter : public touchgfx::Presenter, public ModelListener
{
public:
    Screen1Presenter(Screen1View& v);

    virtual void activate();
    virtual void deactivate();

    virtual ~Screen1Presenter() {}

    /* From the model */
    virtual void transportChanged(uint8_t transport, int8_t step);
    virtual void controlsChanged(int16_t framing, uint16_t exposure);
    virtual void inputsChanged(uint8_t present);
    virtual void machineLinkChanged(bool alive);
    virtual void tensionChanged(bool on);
    virtual void lampChanged(bool on);
    virtual void fpsSetChanged(uint8_t fps);
    virtual void transportBlocked(uint8_t reason);
    virtual void telemetryUpdated(int32_t frame, uint16_t fpsX100, uint16_t flags, uint8_t machineTransport);

    /* From the view: a touch button, as a Model::Action */
    void buttonPressed(uint8_t action);

private:
    Screen1Presenter();

    Screen1View& view;
};

#endif // SCREEN1PRESENTER_HPP

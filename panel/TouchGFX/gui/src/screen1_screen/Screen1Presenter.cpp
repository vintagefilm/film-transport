#include <gui/screen1_screen/Screen1View.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>

Screen1Presenter::Screen1Presenter(Screen1View& v)
    : view(v)
{
}

void Screen1Presenter::activate()
{
    view.showTransport(model->transport(), 0, model->stoppedFrom());
    view.showControls(model->framing(), model->exposure());
    view.showInputs(model->inputsPresent());
    view.showMachineLink(model->machineAlive());
    view.showTension(model->tension());
    view.showLamp(model->lamp());
    view.showFpsSet(model->fpsSet());
}

void Screen1Presenter::deactivate()
{
}

void Screen1Presenter::transportChanged(uint8_t transport, int8_t step)
{
    view.showTransport(transport, step, model->stoppedFrom());
}

void Screen1Presenter::controlsChanged(int16_t framing, uint16_t exposure)
{
    view.showControls(framing, exposure);
}

void Screen1Presenter::inputsChanged(uint8_t present)
{
    view.showInputs(present);
}

void Screen1Presenter::machineLinkChanged(bool alive)
{
    view.showMachineLink(alive);
}

void Screen1Presenter::telemetryUpdated(int32_t frame, uint16_t fpsX100, uint16_t flags, uint8_t machineTransport)
{
    view.showTelemetry(frame, fpsX100, flags, machineTransport);
}

void Screen1Presenter::tensionChanged(bool on)
{
    view.showTension(on);
}

void Screen1Presenter::fpsSetChanged(uint8_t fps)
{
    view.showFpsSet(fps);
}

void Screen1Presenter::lampChanged(bool on)
{
    view.showLamp(on);
}

void Screen1Presenter::transportBlocked(uint8_t reason)
{
    view.showBlocked(reason);
}

void Screen1Presenter::buttonPressed(uint8_t action)
{
    model->doAction(action);
}

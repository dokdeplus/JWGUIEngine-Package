// A module with a screen of its own: the ModuleScreens app shows it in a
// UIModuleView and never needs to know what is on it. Each firmware brings
// its own screen (--firmware 1: a pump, --firmware 2: a mixer), built here
// with the engine's controls, drawn in this process and handed to the app as
// a picture; the app hands back the mouse, the keys and typed text (Korean
// input too).
//
// Some steps are the app's, not the module's: a confirmation over the whole
// window (app.confirm), a sequence the app runs with its own machinery
// (app.sequence). The module asks with a request and goes on when the app
// answers (ModuleHost::Call; the app's ModuleProcess::OnRequestAsync).
//
// What it answers:   panel.crash   writes through a null pointer (the app's own
//                                  "Crash it" button; the screen has one too)
// What it sends:     panel.event   { "text": ... } for the app's log
#include "EntryPoint.h"     // Windows: a program without a console window
#include "Application.h"
#include "Diagnostics.h"
#include "ModuleHost.h"
#include "ModuleScreen.h"
#include "UIButton.h"
#include "UIComboBox.h"
#include "UIEditBox.h"
#include "UILineChart.h"
#include "UIListBox.h"
#include "UIPanel.h"
#include "UIProgressBar.h"
#include "UIRadialGauge.h"
#include "UISlider.h"
#include "UIStatic.h"
#include "UISwitch.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

using namespace jwgui;

namespace {

ModuleHost* g_host = nullptr;

template <typename T>
std::shared_ptr<T> Styled(std::shared_ptr<T> view) {
    view->SetStyle(Application::Get()->GetDefaultStyle());
    return view;
}

std::shared_ptr<UIPanel> Box(FlexDirection direction, float gap, bool background) {
    auto panel = Styled(std::make_shared<UIPanel>(0.0f, 0.0f, 0.0f, 0.0f));
    panel->SetDrawBackground(background);
    panel->SetLayoutType(LayoutType::Flex);
    panel->GetLayoutNode()->SetFlexDirection(direction);
    panel->GetLayoutNode()->SetAlignItems(AlignItems::Stretch);
    panel->GetLayoutNode()->SetGap(gap);
    if (background) panel->GetLayoutNode()->SetPadding(Thickness(14.0f));
    return panel;
}

std::shared_ptr<UIStatic> Text(const std::string& text) {
    auto label = Styled(std::make_shared<UIStatic>(0.0f, 0.0f, 0.0f, 0.0f));
    label->SetText(text);
    return label;
}

std::shared_ptr<UIButton> Button(const std::string& text, std::function<void()> onClick) {
    auto button = Styled(std::make_shared<UIButton>(0.0f, 0.0f, 0.0f, 0.0f));
    button->SetText(text);
    button->ClickEvent.AddListener([onClick](UIRenderView*, const EventArgs&) { onClick(); });
    return button;
}

void Tell(const std::string& text) {
    JsonValue event = JsonValue::MakeObject();
    event.Set("text", JsonValue::MakeString(text));
    g_host->Notify("panel.event", event);
}

void Crash() {
    Diagnostics::Log("panel.crash: writing through a null pointer");
    volatile int* nothing = nullptr;
    *nothing = 1;
}

double Seconds() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// Firmware 1: a pump. Its pressure follows the set point while it runs.
std::shared_ptr<UIPanel> PumpScreen(ModuleHost& host) {
    auto root = Box(FlexDirection::Column, 10.0f, true);
    root->AddControl(Text("Pump controller - firmware 1.x (drawn by PanelModule)"))
        ->SetHeight({ SizingMode::Fixed, 20.0f });

    auto row = Box(FlexDirection::Row, 14.0f, false);
    root->AddControl(row)->SetFlexGrow(1.0f);
    auto gauge = Styled(std::make_shared<UIRadialGauge>(0.0f, 0.0f, 0.0f, 0.0f));
    gauge->SetRange(0.0, 10.0);
    gauge->SetUnit("bar");
    gauge->SetDecimals(1);
    gauge->SetCaption("Pressure");
    gauge->SetZones("0-7:normal; 7-8.5:warn; 8.5-10:alarm");
    row->AddControl(gauge)->SetFlexGrow(1.0f);

    auto side = Box(FlexDirection::Column, 8.0f, false);
    row->AddControl(side)->SetFlexGrow(1.0f);
    auto setLabel = Text("Set point: 4.0 bar");
    side->AddControl(setLabel)->SetHeight({ SizingMode::Fixed, 20.0f });
    auto slider = Styled(std::make_shared<UISlider>(0.0f, 0.0f, 0.0f, 0.0f));
    slider->SetRange(0.0, 10.0);
    slider->SetStep(0.5);
    slider->SetValue(4.0);
    side->AddControl(slider)->SetHeight({ SizingMode::Fixed, 28.0f });
    auto pump = Styled(std::make_shared<UISwitch>(0.0f, 0.0f, 0.0f, 0.0f));
    pump->SetOnText("Pump on");
    pump->SetOffText("Pump off");
    pump->SetTextVisible(true);
    pump->SetChecked(true);
    side->AddControl(pump)->SetHeight({ SizingMode::Fixed, 28.0f });
    side->AddControl(Text("Operator note"))->SetHeight({ SizingMode::Fixed, 20.0f });
    auto note = Styled(std::make_shared<UIEditBox>(0.0f, 0.0f, 0.0f, 0.0f));
    note->SetPlaceholder("Type a note (한글도 됩니다)");
    side->AddControl(note)->SetHeight({ SizingMode::Fixed, 30.0f });
    auto calibration = Text("Calibration: not done");
    side->AddControl(calibration)->SetHeight({ SizingMode::Fixed, 20.0f });

    auto buttons = Box(FlexDirection::Row, 8.0f, false);
    root->AddControl(buttons)->SetHeight({ SizingMode::Fixed, 32.0f });
    // The app asks the operator, over its whole window; the module waits for the answer.
    std::weak_ptr<UIStatic> weakCalibration = calibration;
    buttons->AddControl(Button("Calibrate...", [&host, weakCalibration]() {
        if (auto label = weakCalibration.lock()) label->SetText("Calibration: waiting for the operator");
        JsonValue ask = JsonValue::MakeObject();
        ask.Set("title", JsonValue::MakeString("Calibrate the pump"));
        ask.Set("message", JsonValue::MakeString("The pump stops for 10 seconds while it is calibrated. Go on?"));
        host.Call("app.confirm", ask, [weakCalibration](const JsonRpcResult& r) {
            auto label = weakCalibration.lock();
            if (!label) return;
            if (!r.ok) label->SetText("Calibration: " + r.errorMessage);
            else label->SetText(r.result["yes"].Bool() ? "Calibration: done" : "Calibration: cancelled by the operator");
            Tell(label->GetText());
        }, 120000);
    }))->SetFlexGrow(1.0f);
    buttons->AddControl(Button("Crash this module", []() { Crash(); }))->SetFlexGrow(1.0f);

    std::weak_ptr<UIStatic> weakSet = setLabel;
    slider->ValueChangedEvent.AddListener([weakSet](UIRenderView*, const double& value) {
        char text[64];
        std::snprintf(text, sizeof(text), "Set point: %.1f bar", value);
        if (auto label = weakSet.lock()) label->SetText(text);
    });
    pump->ToggleEvent.AddListener([](UIRenderView*, const ToggleEventArgs& e) {
        Tell(e.isChecked ? "The pump was switched on" : "The pump was switched off");
    });
    note->TextEditedEvent.AddListener([](UIRenderView*, const std::string& text) { Tell("Note: " + text); });

    std::weak_ptr<UIRadialGauge> weakGauge = gauge;
    std::weak_ptr<UISlider> weakSlider = slider;
    std::weak_ptr<UISwitch> weakPump = pump;
    auto pressure = std::make_shared<double>(0.0);
    host.SetInterval(100, [weakGauge, weakSlider, weakPump, pressure]() {
        auto g = weakGauge.lock();
        auto s = weakSlider.lock();
        auto p = weakPump.lock();
        if (!g || !s || !p) return;
        const double target = p->IsChecked() ? s->GetValue() : 0.0;
        *pressure += (target - *pressure) * 0.12 + 0.05 * std::sin(Seconds() * 7.0);
        g->SetValue(std::clamp(*pressure, 0.0, 10.0));
    });
    return root;
}

// Firmware 2: a mixer, laid out otherwise, with a sequence the app runs.
std::shared_ptr<UIPanel> MixerScreen(ModuleHost& host) {
    auto root = Box(FlexDirection::Column, 10.0f, true);
    root->AddControl(Text("Mixer - firmware 2.x (drawn by PanelModule)"))->SetHeight({ SizingMode::Fixed, 20.0f });

    auto top = Box(FlexDirection::Row, 8.0f, false);
    root->AddControl(top)->SetHeight({ SizingMode::Fixed, 30.0f });
    top->AddControl(Text("Mode"))->SetWidth({ SizingMode::Fixed, 44.0f });
    auto mode = Styled(std::make_shared<UIComboBox>(0.0f, 0.0f, 0.0f, 0.0f));
    mode->AddItem("Auto");
    mode->AddItem("Manual");
    mode->AddItem("Slow stir");
    mode->SetSelectedIndex(0);
    top->AddControl(mode)->SetFlexGrow(1.0f);

    auto chart = Styled(std::make_shared<UILineChart>(0.0f, 0.0f, 0.0f, 0.0f));
    chart->AddSeries("Temperature");
    chart->AddSeries("Speed");
    chart->SetSeriesColor(0, "#FF8A65");
    chart->SetSeriesColor(1, "#4FC3F7");
    chart->SetMaxPoints(80);
    chart->SetAnimate(false);
    chart->SetLegendName("Top");
    root->AddControl(chart)->SetFlexGrow(1.0f);

    auto alarms = Styled(std::make_shared<UIListBox>(0.0f, 0.0f, 0.0f, 0.0f));
    alarms->AddItem("08:12  Lid closed");
    alarms->AddItem("08:15  Batch 41 started");
    root->AddControl(alarms)->SetHeight({ SizingMode::Fixed, 64.0f });

    auto progress = Styled(std::make_shared<UIProgressBar>(0.0f, 0.0f, 0.0f, 0.0f));
    progress->SetRange(0.0, 100.0);
    root->AddControl(progress)->SetHeight({ SizingMode::Fixed, 14.0f });

    auto buttons = Box(FlexDirection::Row, 8.0f, false);
    root->AddControl(buttons)->SetHeight({ SizingMode::Fixed, 32.0f });
    std::weak_ptr<UIListBox> weakAlarms = alarms;
    auto lines = std::make_shared<int>(2);
    // The cleaning sequence is the app's: it drives valves the module does
    // not know about. The module asks and shows the result.
    buttons->AddControl(Button("Run cleaning (by the app)", [&host, weakAlarms, lines]() {
        if (auto list = weakAlarms.lock()) {
            list->AddItem("Cleaning: asked the app");
            list->EnsureVisible((*lines)++);
        }
        JsonValue ask = JsonValue::MakeObject();
        ask.Set("name", JsonValue::MakeString("Cleaning"));
        host.Call("app.sequence", ask, [weakAlarms, lines](const JsonRpcResult& r) {
            auto list = weakAlarms.lock();
            if (!list) return;
            list->AddItem(r.ok ? "Cleaning: done by the app, " + r.result["steps"].Str() + " steps"
                               : "Cleaning: " + r.errorMessage);
            list->EnsureVisible((*lines)++);
        }, 120000);
    }))->SetFlexGrow(1.0f);
    buttons->AddControl(Button("Crash this module", []() { Crash(); }))->SetFlexGrow(1.0f);

    mode->SelectionChangedEvent.AddListener([](UIRenderView* view, const SelectionEventArgs&) {
        Tell("Mode: " + static_cast<UIComboBox*>(view)->GetText());
    });

    std::weak_ptr<UILineChart> weakChart = chart;
    std::weak_ptr<UIProgressBar> weakProgress = progress;
    std::weak_ptr<UIComboBox> weakMode = mode;
    host.SetInterval(150, [weakChart, weakProgress, weakMode]() {
        auto c = weakChart.lock();
        auto p = weakProgress.lock();
        auto m = weakMode.lock();
        if (!c || !p || !m) return;
        const double t = Seconds();
        const double speed = m->GetSelectedIndex() == 2 ? 20.0 : (m->GetSelectedIndex() == 1 ? 45.0 : 60.0);
        c->Append(0, 40.0 + 8.0 * std::sin(t * 0.6));
        c->Append(1, speed + 6.0 * std::sin(t * 2.3));
        p->SetValue(std::fmod(t * 4.0, 100.0));
    });
    return root;
}

} // namespace

int main(int argc, char** argv) {
    int firmware = 1;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--firmware") == 0) firmware = std::atoi(argv[i + 1]);
    }

    ModuleHost host("PanelModule", firmware == 2 ? "2.0.0" : "1.3.0");
    g_host = &host;
    host.SetInfo("firmware", JsonValue::MakeString(firmware == 2 ? "2.x" : "1.x"));
    host.OnRequest("panel.crash", [](const JsonValue&) -> JsonValue {
        Crash();
        return JsonValue();
    });

    // The screen: made before Run, drawn for the place the app gives it.
    ModuleScreen screen(host);
    screen.SetRoot(firmware == 2 ? MixerScreen(host) : PumpScreen(host));
    return host.Run(argc, argv);
}

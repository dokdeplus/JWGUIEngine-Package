// An app whose device code runs in programs of its own (modules). Each card
// is one module (DeviceModule, firmware 1 or 2) that the app started with
// ModuleProcess: its state, what it says, and buttons that make it crash or
// hang. The module comes back on its own; the app keeps running.
//
// The lower row does the same to the app itself: work that throws, a view
// touched from a worker thread, a UI thread that stops for 7 s. Each one is
// caught or noticed and listed under "Reports" (Diagnostics), and a crash of
// a module leaves a report in its folder (CrashReporter).
#include "EntryPoint.h"     // gives Windows its WinMain; include it in one .cpp only
#include "Application.h"
#include "ModuleProcess.h"
#include "UIButton.h"
#include "UILamp.h"
#include "UILineChart.h"
#include "UIListBox.h"
#include "UIPanel.h"
#include "UIStatic.h"

#include <chrono>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace jwgui;

namespace {

// Every view takes the style itself (the app's default here).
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

// One module and its card.
struct DeviceCard {
    std::unique_ptr<ModuleProcess> module;
    std::shared_ptr<UILamp> lamp;
    std::shared_ptr<UIStatic> state;
    std::shared_ptr<UIStatic> reading;
    std::shared_ptr<UILineChart> chart;
    std::string color;  // the line's, set once the series exists

    void ShowState() {
        const ModuleState s = module->GetState();
        lamp->SetColor(s == ModuleState::Running ? "ok" : (s == ModuleState::Failed ? "alarm" : "warn"));
        lamp->SetLampState(s == ModuleState::Running ? LampState::On : (s == ModuleState::Stopped ? LampState::Off : LampState::Blink));
        std::string text = ModuleStateName(s);
        const JsonValue& info = module->Info();
        if (s == ModuleState::Running) {
            text += "   pid " + info["pid"].Str() + "   v" + info["version"].Str() + "   firmware " + info["firmware"].Str();
        }
        text += "   restarts " + std::to_string(module->RestartCount());
        if (s != ModuleState::Running && !module->LastProblem().empty()) text += "   (" + module->LastProblem() + ")";
        state->SetText(text);
    }
};

class MultiProcessApp : public Application {
public:
    void OnInit() override {
        WindowCreateOptions options = GetWindowOptions();
        options.width = 1000;
        options.height = 680;
        options.title = L"MultiProcess - modules in their own processes";
        SetWindowOptions(options);

        // Reports from anywhere (any thread) are shown on the UI thread.
        Diagnostics::SetErrorHandler([this](const ErrorReport& report) {
            Post([this, report]() { AddReport(report); });
        });
        // Watch the UI thread: a report after 3 s without an answer.
        WatchdogOptions watchdog;
        watchdog.hangMs = 3000;
        SetWatchdog(watchdog);

        auto root = Box(FlexDirection::Column, 12.0f, true);
        SetRootView(root);
        root->AddControl(Text("Each card is a module: a program of its own that this app started and talks to. "
                              "Crash or hang one; the app goes on and starts it again."))
            ->SetHeight({ SizingMode::Fixed, 22.0f });

        auto cards = Box(FlexDirection::Row, 12.0f, false);
        root->AddControl(cards)->SetFlexGrow(1.0f);
        for (int firmware = 1; firmware <= 2; ++firmware) {
            cards->AddControl(MakeCard(firmware))->SetFlexGrow(1.0f);
        }

        auto app = Box(FlexDirection::Column, 8.0f, true);
        root->AddControl(app)->SetHeight({ SizingMode::Fixed, 280.0f });
        app->AddControl(Text("This app"))->SetHeight({ SizingMode::Fixed, 20.0f });
        auto buttons = Box(FlexDirection::Row, 8.0f, false);
        app->AddControl(buttons)->SetHeight({ SizingMode::Fixed, 32.0f });
        buttons->AddControl(Button("Throw in posted work", [this]() {
            Post([]() { throw std::runtime_error("a bug in posted work"); });
        }))->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Throw on a worker", [this]() {
            RunAsync([]() { throw std::runtime_error("a bug in RunAsync work"); });
        }))->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Touch a view from a worker", []() {
            // A mistake the engine reports (once per place). The view here is
            // a new one outside the window, so the mistake does no harm.
            std::thread([]() {
                auto view = std::make_shared<UIRenderView>(0.0f, 0.0f, 10.0f, 10.0f);
                view->AddChild(std::make_shared<UIRenderView>(0.0f, 0.0f, 1.0f, 1.0f));
            }).detach();
        }))->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Freeze the UI for 7 s", []() {
            std::this_thread::sleep_for(std::chrono::seconds(7));
        }))->SetFlexGrow(1.0f);
        app->AddControl(Text("Reports"))->SetHeight({ SizingMode::Fixed, 20.0f });
        m_reports = Styled(std::make_shared<UIListBox>(0.0f, 0.0f, 0.0f, 0.0f));
        app->AddControl(m_reports)->SetFlexGrow(1.0f);
        AddLine("Crash reports go to " + CrashReporter::Folder() + " (the modules': their own folder).");
    }

private:
    std::vector<std::unique_ptr<DeviceCard>> m_cards;
    std::shared_ptr<UIListBox> m_reports;
    int m_lines = 0;

    std::shared_ptr<UIPanel> MakeCard(int firmware) {
        auto card = std::make_unique<DeviceCard>();
        DeviceCard* c = card.get();
        auto panel = Box(FlexDirection::Column, 8.0f, true);

        auto title = Box(FlexDirection::Row, 8.0f, false);
        panel->AddControl(title)->SetHeight({ SizingMode::Fixed, 26.0f });
        c->lamp = Styled(std::make_shared<UILamp>(0.0f, 0.0f, 0.0f, 0.0f));
        title->AddControl(c->lamp)->SetWidth({ SizingMode::Fixed, 26.0f });
        title->AddControl(Text("Device " + std::string(firmware == 1 ? "A" : "B") + "  (DeviceModule --firmware " +
                               std::to_string(firmware) + ")"))
            ->SetFlexGrow(1.0f);
        c->state = Text("");
        panel->AddControl(c->state)->SetHeight({ SizingMode::Fixed, 20.0f });
        c->reading = Text("Reading: -");
        panel->AddControl(c->reading)->SetHeight({ SizingMode::Fixed, 20.0f });
        c->chart = Styled(std::make_shared<UILineChart>(0.0f, 0.0f, 0.0f, 0.0f));
        c->chart->SetMaxPoints(60);
        c->chart->SetLegendName("None");
        c->chart->SetAnimate(false);
        c->color = firmware == 1 ? "#4FC3F7" : "#FFB74D";
        panel->AddControl(c->chart)->SetFlexGrow(1.0f);

        auto buttons = Box(FlexDirection::Row, 8.0f, false);
        panel->AddControl(buttons)->SetHeight({ SizingMode::Fixed, 32.0f });
        buttons->AddControl(Button("Read", [this, c]() {
            c->module->Call("device.read", JsonValue(), [this, c](const JsonRpcResult& r) {
                if (r.ok) {
                    char text[64];
                    std::snprintf(text, sizeof(text), "Reading: %.2f (asked)", r.result["value"].Num());
                    c->reading->SetText(text);
                } else {
                    AddLine(c->module->Options().name + ": " + r.errorMessage);
                }
            });
        }))->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Crash it", [c]() { c->module->Call("device.crash", JsonValue(), nullptr); }))
            ->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Hang it", [c]() { c->module->Call("device.hang", JsonValue(), nullptr, 60000); }))
            ->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Restart", [c]() { c->module->Restart(); }))->SetFlexGrow(1.0f);

        ModuleOptions options;
        options.name = firmware == 1 ? "Device A" : "Device B";
        options.process.program = ModuleProcess::ProgramPath("DeviceModule");
        options.process.args = { "--firmware", std::to_string(firmware) };
        c->module = std::make_unique<ModuleProcess>(options);
        c->module->onStateChanged = [c](ModuleState) { c->ShowState(); };
        c->module->onOutputLine = [this, c](const std::string& line) { AddLine(c->module->Options().name + " says: " + line); };
        c->module->OnNotification("device.value", [c](const JsonValue& v) {
            const double value = v["value"].Num();
            c->chart->Append(0, value);
            if (!c->color.empty()) {
                c->chart->SetSeriesColor(0, c->color);
                c->color.clear();
            }
            char text[64];
            std::snprintf(text, sizeof(text), "Reading: %.2f", value);
            c->reading->SetText(text);
        });
        std::string error;
        if (!c->module->Start(&error)) AddLine(options.name + " did not start: " + error);
        c->ShowState();
        m_cards.push_back(std::move(card));
        return panel;
    }

    void AddReport(const ErrorReport& report) {
        static const char* kinds[] = { "exception", "wrong thread", "not answering", "answering again", "ipc", "module", "other" };
        AddLine(std::string("[") + kinds[static_cast<int>(report.kind)] + "] " + report.where + ": " + report.message);
    }

    void AddLine(const std::string& line) {
        if (!m_reports) return;
        m_reports->AddItem(line);
        if (++m_lines > 200) {
            m_reports->RemoveItem(0);
            --m_lines;
        }
        m_reports->EnsureVisible(m_lines - 1);  // the newest in view
    }
};

} // namespace

int main(int, char**) {
    MultiProcessApp app;
    return app.Run();
}

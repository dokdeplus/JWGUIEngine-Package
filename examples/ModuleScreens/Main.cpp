// An app that shows screens it does not know: each device card holds a
// UIModuleView, and the module program behind it (PanelModule, firmware 1 or
// 2) builds and draws its own screen in its own process. A new firmware
// brings a new screen with its module; this app stays as it is.
//
// The app still owns some steps: when a module asks (app.confirm), the app
// asks the operator with its own dialog over the whole window; for
// app.sequence it runs a sequence of its own and answers when it ends
// (ModuleProcess::OnRequestAsync). Crash a module from its card or from its
// own screen: the card dims, the app goes on, and the screen comes back.
#include "EntryPoint.h"     // gives Windows its WinMain; include it in one .cpp only
#include "Application.h"
#include "ModuleProcess.h"
#include "UIButton.h"
#include "UILamp.h"
#include "UIListBox.h"
#include "UIMessageBox.h"
#include "UIModuleView.h"
#include "UIPanel.h"
#include "UIProgressBar.h"
#include "UIStatic.h"

#include <memory>
#include <string>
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
    if (background) panel->GetLayoutNode()->SetPadding(Thickness(12.0f));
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

struct Slot {
    std::shared_ptr<ModuleProcess> module;
    std::shared_ptr<UIModuleView> view;
    std::shared_ptr<UILamp> lamp;
    std::shared_ptr<UIStatic> state;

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
        state->SetText(text);
    }
};

class ModuleScreensApp : public Application {
public:
    void OnInit() override {
        WindowCreateOptions options = GetWindowOptions();
        options.width = 1180;
        options.height = 760;
        options.title = L"ModuleScreens - screens drawn by modules";
        SetWindowOptions(options);

        Diagnostics::SetErrorHandler([this](const ErrorReport& report) {
            Post([this, report]() { AddLine("[report] " + report.where + ": " + report.message); });
        });

        auto root = Box(FlexDirection::Column, 10.0f, true);
        SetRootView(root);
        root->AddControl(Text("Each card's screen is drawn by its module, a program of its own. "
                              "This app does not know what is on it; it shows the picture and hands over the input."))
            ->SetHeight({ SizingMode::Fixed, 20.0f });

        auto cards = Box(FlexDirection::Row, 10.0f, false);
        root->AddControl(cards)->SetFlexGrow(1.0f);
        for (int firmware = 1; firmware <= 2; ++firmware) cards->AddControl(MakeSlot(firmware))->SetFlexGrow(1.0f);

        auto own = Box(FlexDirection::Column, 6.0f, true);
        root->AddControl(own)->SetHeight({ SizingMode::Fixed, 190.0f });
        own->AddControl(Text("This app: what the modules asked it, and its own sequences"))
            ->SetHeight({ SizingMode::Fixed, 20.0f });
        m_progress = Styled(std::make_shared<UIProgressBar>(0.0f, 0.0f, 0.0f, 0.0f));
        m_progress->SetRange(0.0, 100.0);
        own->AddControl(m_progress)->SetHeight({ SizingMode::Fixed, 12.0f });
        m_log = Styled(std::make_shared<UIListBox>(0.0f, 0.0f, 0.0f, 0.0f));
        own->AddControl(m_log)->SetFlexGrow(1.0f);
    }

    void OnDestroy() override {
        // The module views first: they stop showing, then the modules end.
        for (auto& slot : m_slots) slot->view->SetModule(nullptr);
        m_slots.clear();
        Application::OnDestroy();
    }

private:
    std::vector<std::unique_ptr<Slot>> m_slots;
    std::shared_ptr<UIListBox> m_log;
    std::shared_ptr<UIProgressBar> m_progress;
    int m_lines = 0;
    bool m_sequenceRunning = false;

    std::shared_ptr<UIPanel> MakeSlot(int firmware) {
        auto slot = std::make_unique<Slot>();
        Slot* s = slot.get();
        auto panel = Box(FlexDirection::Column, 8.0f, true);

        auto title = Box(FlexDirection::Row, 8.0f, false);
        panel->AddControl(title)->SetHeight({ SizingMode::Fixed, 24.0f });
        s->lamp = Styled(std::make_shared<UILamp>(0.0f, 0.0f, 0.0f, 0.0f));
        title->AddControl(s->lamp)->SetWidth({ SizingMode::Fixed, 24.0f });
        title->AddControl(Text(std::string(firmware == 1 ? "Device A" : "Device B") + "  (PanelModule --firmware " +
                               std::to_string(firmware) + ")"))
            ->SetFlexGrow(1.0f);
        s->state = Text("");
        panel->AddControl(s->state)->SetHeight({ SizingMode::Fixed, 20.0f });

        // The module's screen.
        s->view = Styled(std::make_shared<UIModuleView>(0.0f, 0.0f, 0.0f, 0.0f));
        panel->AddControl(s->view)->SetFlexGrow(1.0f);

        auto buttons = Box(FlexDirection::Row, 8.0f, false);
        panel->AddControl(buttons)->SetHeight({ SizingMode::Fixed, 32.0f });
        buttons->AddControl(Button("Crash it", [s]() { s->module->Call("panel.crash", JsonValue(), nullptr); }))
            ->SetFlexGrow(1.0f);
        buttons->AddControl(Button("Restart", [s]() { s->module->Restart(); }))->SetFlexGrow(1.0f);

        ModuleOptions options;
        options.name = firmware == 1 ? "Device A" : "Device B";
        options.process.program = ModuleProcess::ProgramPath("PanelModule");
        options.process.args = { "--firmware", std::to_string(firmware) };
        s->module = std::make_shared<ModuleProcess>(options);
        s->module->onStateChanged = [s](ModuleState) { s->ShowState(); };
        s->module->onOutputLine = [this, s](const std::string& line) { AddLine(s->module->Options().name + " says: " + line); };
        s->module->OnNotification("panel.event", [this, s](const JsonValue& v) {
            AddLine(s->module->Options().name + ": " + v["text"].Str());
        });
        // Steps that are the app's: answered when the operator or the sequence is done.
        s->module->OnRequestAsync("app.confirm", [this, s](const JsonValue& params, JsonRpcAnswer answer) {
            AddLine(s->module->Options().name + " asks: " + params["title"].Str());
            auto box = Styled(std::make_shared<UIMessageBox>());
            box->SetTitle(s->module->Options().name + ": " + params["title"].Str());
            box->SetMessage(params["message"].Str());
            box->SetType(MessageBoxType::YesNo);
            box->ResultEvent.AddListener([this, s, answer](UIRenderView*, const MessageBoxResultEventArgs& e) {
                const bool yes = e.result == MessageBoxResult::Yes;
                JsonValue out = JsonValue::MakeObject();
                out.Set("yes", JsonValue::MakeBool(yes));
                answer.Result(out);
                AddLine(std::string("The operator answered ") + (yes ? "yes" : "no") + " to " + s->module->Options().name);
            });
            box->ShowMessageBox(GetRootView());
        });
        s->module->OnRequestAsync("app.sequence", [this, s](const JsonValue& params, JsonRpcAnswer answer) {
            RunSequence(s->module->Options().name + ": " + params["name"].Str(), answer);
        });
        s->view->SetModule(s->module);
        std::string error;
        if (!s->module->Start(&error)) AddLine(options.name + " did not start: " + error);
        s->ShowState();
        m_slots.push_back(std::move(slot));
        return panel;
    }

    // A sequence of the app's own (valves, other devices): steps on a timer,
    // then the module's answer.
    void RunSequence(const std::string& name, JsonRpcAnswer answer) {
        if (m_sequenceRunning) {
            answer.Error(-32050, "the app is running another sequence");
            return;
        }
        m_sequenceRunning = true;
        static const char* kSteps[] = { "closing the inlet valve", "rinsing with water", "draining", "opening the inlet valve" };
        const int count = static_cast<int>(sizeof(kSteps) / sizeof(kSteps[0]));
        auto step = std::make_shared<int>(0);
        AddLine(name + " - started by the app");
        auto next = std::make_shared<std::function<void()>>();
        *next = [this, name, answer, step, count, next]() {
            if (*step < count) {
                AddLine(name + " - step " + std::to_string(*step + 1) + "/" + std::to_string(count) + ": " + kSteps[*step]);
                m_progress->SetValue(100.0 * (*step + 1) / count);
                ++*step;
                SetTimeout(700, *next);
                return;
            }
            JsonValue out = JsonValue::MakeObject();
            out.Set("steps", JsonValue::MakeNumber(count));
            answer.Result(out);
            AddLine(name + " - done");
            m_progress->SetValue(0.0);
            m_sequenceRunning = false;
            *next = nullptr;   // lets the closure go
        };
        (*next)();
    }

    void AddLine(const std::string& line) {
        if (!m_log) return;
        m_log->AddItem(line);
        if (++m_lines > 200) {
            m_log->RemoveItem(0);
            --m_lines;
        }
        m_log->EnsureVisible(m_lines - 1);
    }
};

} // namespace

int main(int, char**) {
    ModuleScreensApp app;
    return app.Run();
}

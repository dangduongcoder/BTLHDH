#include <Application.h>
#include <Button.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <StringView.h>
#include <Window.h>

namespace {

constexpr uint32 kTestClick = 0x74657374; // 'test'

class MainWindow : public BWindow {
public:
    MainWindow()
        : BWindow(BRect(100, 100, 440, 240), "Haiku GUI Test",
              B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE),
          fStatus(new BStringView("status", "Click the button to test."))
    {
        auto* button = new BButton("test", "Test button", new BMessage(kTestClick));

        BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
            .SetInsets(B_USE_WINDOW_SPACING)
            .Add(fStatus)
            .Add(button)
            .AddGlue();

        button->SetTarget(this);
    }

    void MessageReceived(BMessage* message) override
    {
        if (message->what == kTestClick) {
            fStatus->SetText("It works! Haiku received the message.");
            return;
        }

        BWindow::MessageReceived(message);
    }

private:
    BStringView* fStatus;
};

class TestApplication : public BApplication {
public:
    TestApplication()
        : BApplication("application/x-vnd.BTLHDH-HaikuGUITest")
    {
    }

    void ReadyToRun() override
    {
        (new MainWindow())->Show();
    }
};

} // namespace

int main()
{
    TestApplication app;
    app.Run();
    return 0;
}

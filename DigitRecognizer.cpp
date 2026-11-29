#include "AppControls.h"
#include "DrawingView.h"

#include <Application.h>
#include <Button.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Message.h>
#include <Messenger.h>
#include <Path.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <sstream>

namespace {

constexpr uint32 kRecognize = 0x70726564;
constexpr uint32 kClear = 0x636c6561;
constexpr uint32 kOpen = 0x6f70656e;
constexpr uint32 kReload = 0x6c6f6164;
constexpr uint32 kDrawingChanged = 0x696e6b64;

class RecognizerWindow : public BWindow {
public:
    explicit RecognizerWindow(const std::string& path)
        : BWindow(BRect(80, 80, 770, 565), "KNN Digit Recognizer",
              B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE | B_AUTO_UPDATE_SIZE_LIMITS),
          fCanvas(new DrawingView(kDrawingChanged)),
          fK(new BTextControl("k", "Neighbors (k):", "5", nullptr)),
          fMetric(ChoiceField("metric", "Distance:", {"Euclidean", "Manhattan"})),
          fVoting(ChoiceField("voting", "Voting:", {"Uniform", "Distance-weighted"})),
          fMode(ChoiceField("mode", "Pixels:", {"Grayscale", "Binary (128)"})),
          fDatasetInfo(new BStringView("dataset", "No dataset loaded")),
          fResult(new BStringView("result", "Prediction: —")),
          fStatus(new BStringView("status", "Save samples, then reload, or open a dataset.")),
          fNeighbors(new BListView("neighbors")),
          fReload(new BButton("reload", "Reload", new BMessage(kReload))),
          fDatasetPath(path)
    {
        auto* open = new BButton("open", "Open dataset…", new BMessage(kOpen));
        auto* clear = new BButton("clear", "Clear drawing", new BMessage(kClear));
        auto* recognize = new BButton("recognize", "Recognize", new BMessage(kRecognize));
        auto* list = new BScrollView("neighborScroll", fNeighbors, 0, false, true);
        list->SetExplicitMinSize(BSize(235, 105));
        fDatasetInfo->SetTruncation(B_TRUNCATE_MIDDLE);

        BLayoutBuilder::Group<>(this, B_VERTICAL)
            .SetInsets(B_USE_WINDOW_SPACING)
            .AddGroup(B_HORIZONTAL)
                .Add(open)
                .Add(fReload)
                .Add(fDatasetInfo, 1)
            .End()
            .AddGroup(B_HORIZONTAL)
                .AddGroup(B_VERTICAL)
                    .Add(fCanvas)
                    .Add(clear)
                    .AddGlue()
                .End()
                .AddGroup(B_VERTICAL)
                    .Add(fK)
                    .Add(fMetric)
                    .Add(fVoting)
                    .Add(fMode)
                    .Add(recognize)
                    .Add(fResult)
                    .Add(new BStringView("neighborHeading", "Nearest neighbors"))
                    .Add(list)
                .End()
            .End()
            .Add(fStatus);

        for (auto* button : {open, fReload, clear, recognize})
            button->SetTarget(this);
        SetDefaultButton(recognize);
        std::error_code error;
        if (path != digits::kDefaultDataset || std::filesystem::exists(path, error) || error)
            LoadDataset(path);
    }

    ~RecognizerWindow() override
    {
        ClearResult();
    }

    void MessageReceived(BMessage* message) override
    {
        switch (message->what) {
            case kOpen:
                OpenDataset();
                break;
            case B_REFS_RECEIVED:
                ReadFileRef(message);
                break;
            case kReload:
                if (!fDatasetPath.empty())
                    LoadDataset(fDatasetPath);
                break;
            case kRecognize:
                Recognize();
                break;
            case kClear:
                fCanvas->Clear();
                ClearResult();
                fStatus->SetText("Drawing cleared.");
                break;
            case kDrawingChanged:
                ClearResult();
                fStatus->SetText(fSamples.empty() ? "Open a dataset to recognize digits."
                                                  : "Draw a digit, then choose Recognize.");
                break;
            default:
                BWindow::MessageReceived(message);
        }
    }

private:
    void OpenDataset()
    {
        if (!fFilePanel) {
            BMessenger target(this);
            fFilePanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target, nullptr,
                B_FILE_NODE, false);
            std::error_code error;
            const auto directory = std::filesystem::absolute(fDatasetPath, error).parent_path();
            if (!error)
                fFilePanel->SetPanelDirectory(directory.c_str());
        }
        fFilePanel->Show();
    }

    void ReadFileRef(BMessage* message)
    {
        entry_ref ref;
        BPath path;
        if (message->FindRef("refs", &ref) != B_OK || path.SetTo(&ref) != B_OK) {
            fStatus->SetText("Could not resolve the selected file.");
            return;
        }
        LoadDataset(path.Path());
    }

    void LoadDataset(const std::string& path)
    {
        std::string error;
        if (!digits::ReadDataset(path, fSamples, error)) {
            fStatus->SetText(error.c_str());
            return;
        }

        fDatasetPath = path;
        std::size_t k = 5;
        if (ReadK(k) && fSamples.size() > 0 && k > fSamples.size())
            fK->SetText(std::to_string(fSamples.size()).c_str());

        const auto name = std::filesystem::path(path).filename().string();
        const auto summary = name + " (" + std::to_string(fSamples.size()) + " samples)";
        fDatasetInfo->SetText(summary.c_str());
        fDatasetInfo->SetToolTip(path.c_str());
        ClearResult();
        fStatus->SetText(fSamples.empty() ? "Dataset is empty. Save samples and choose Reload."
                                          : "Dataset loaded. Draw a digit to begin.");
    }

    bool ReadK(std::size_t& k) const
    {
        const std::string text(fK->Text());
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), k);
        return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
    }

    void ClearResult()
    {
        fResult->SetText("Prediction: —");
        while (auto* item = fNeighbors->RemoveItem(int32(0)))
            delete item;
    }

    void Recognize()
    {
        ClearResult();
        if (fSamples.empty()) {
            fStatus->SetText("Open a dataset containing at least one sample.");
            return;
        }
        const auto query = fCanvas->Vectorize();
        if (!query) {
            fStatus->SetText("Draw a digit before choosing Recognize.");
            return;
        }

        std::size_t k;
        if (!ReadK(k) || k == 0 || k > fSamples.size()) {
            const auto error = "Enter a whole number from 1 to " + std::to_string(fSamples.size())
                + " for k.";
            fStatus->SetText(error.c_str());
            fK->MakeFocus();
            return;
        }

        const auto metric = SelectedIndex(fMetric) == 1
            ? digits::Metric::Manhattan : digits::Metric::Euclidean;
        const auto voting = SelectedIndex(fVoting) == 1
            ? digits::Voting::Weighted : digits::Voting::Uniform;
        const auto mode = SelectedIndex(fMode) == 1
            ? digits::ImageMode::Binary : digits::ImageMode::Grayscale;
        const auto prediction = digits::Predict(fSamples, *query, k, metric, voting, mode);
        if (!prediction) {
            fStatus->SetText("Could not classify the drawing.");
            return;
        }

        std::ostringstream result;
        result << "Prediction: " << prediction->label << "    "
               << prediction->supportingVotes << '/' << prediction->totalVotes << " votes";
        if (voting == digits::Voting::Weighted)
            result << "    " << std::fixed << std::setprecision(1)
                   << prediction->scoreShare * 100 << "% of weight";
        fResult->SetText(result.str().c_str());

        for (std::size_t i = 0; i < prediction->neighbors.size(); ++i) {
            const auto& neighbor = prediction->neighbors[i];
            std::ostringstream row;
            row << i + 1 << ".  Digit " << neighbor.label << "    Distance "
                << std::fixed << std::setprecision(2) << neighbor.distance;
            fNeighbors->AddItem(new BStringItem(row.str().c_str()));
        }
        fStatus->SetText(prediction->totalVotes < k
            ? "Only exact matches voted." : "Recognition complete.");
    }

    DrawingView* fCanvas;
    BTextControl* fK;
    BMenuField* fMetric;
    BMenuField* fVoting;
    BMenuField* fMode;
    BStringView* fDatasetInfo;
    BStringView* fResult;
    BStringView* fStatus;
    BListView* fNeighbors;
    BButton* fReload;
    std::unique_ptr<BFilePanel> fFilePanel;
    std::vector<digits::Sample> fSamples;
    std::string fDatasetPath;
};

class RecognizerApplication : public BApplication {
public:
    explicit RecognizerApplication(const char* path)
        : BApplication("application/x-vnd.BTLHDH-DigitRecognizer"), fPath(path)
    {
    }

    void ReadyToRun() override
    {
        (new RecognizerWindow(fPath))->Show();
    }

private:
    std::string fPath;
};

} // namespace

int main(int argc, char** argv)
{
    RecognizerApplication app(argc > 1 ? argv[1] : digits::kDefaultDataset);
    app.Run();
}

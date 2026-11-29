#include "AppControls.h"
#include "DrawingView.h"

#include <Alert.h>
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
#include <Window.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <utility>

namespace {

constexpr uint32 kOpen = 0x6f70656e;
constexpr uint32 kSave = 0x73617665;
constexpr uint32 kAdd = 0x61646420;
constexpr uint32 kClear = 0x636c6561;
constexpr uint32 kSelect = 0x73656c65;
constexpr uint32 kChangeLabel = 0x6c616265;
constexpr uint32 kReplace = 0x7265706c;
constexpr uint32 kDelete = 0x64656c65;

BMenuField* DigitField(const char* name, const char* label)
{
    return ChoiceField(name, label, {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"});
}

class SamplePreview : public BView {
public:
    SamplePreview() : BView("preview", B_WILL_DRAW)
    {
        const BSize size(kSide - 1, kSide - 1);
        SetExplicitMinSize(size);
        SetExplicitMaxSize(size);
        SetExplicitPreferredSize(size);
    }

    void SetPixels(const digits::Pixels* pixels)
    {
        fPixels = pixels != nullptr ? std::optional<digits::Pixels>(*pixels) : std::nullopt;
        Invalidate();
    }

    void Draw(BRect) override
    {
        if (fPixels) {
            for (int y = 0; y < digits::kImageSide; ++y) {
                for (int x = 0; x < digits::kImageSide; ++x) {
                    const auto shade = static_cast<uint8>(255 - (*fPixels)[y * digits::kImageSide + x]);
                    SetHighColor(shade, shade, shade);
                    FillRect(BRect(x * kScale + 1, y * kScale + 1,
                        (x + 1) * kScale, (y + 1) * kScale));
                }
            }
        } else {
            SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
            FillRect(Bounds());
        }
        SetHighColor(ui_color(B_CONTROL_BORDER_COLOR));
        StrokeRect(Bounds());
    }

private:
    static constexpr int kScale = 4;
    static constexpr int kSide = digits::kImageSide * kScale + 2;
    std::optional<digits::Pixels> fPixels;
};

class DatasetWindow : public BWindow {
public:
    explicit DatasetWindow(const std::string& path)
        : BWindow(BRect(80, 80, 790, 540), "Digit Dataset Creator",
              B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE | B_AUTO_UPDATE_SIZE_LIMITS),
          fCanvas(new DrawingView),
          fDigit(DigitField("digit", "New sample label:")),
          fEditDigit(DigitField("editDigit", "Selected label:")),
          fFile(new BStringView("file", "No dataset open")),
          fState(new BStringView("state", "")),
          fCounts(new BStringView("counts", "")),
          fStatus(new BStringView("status", "")),
          fList(new BListView("samples")),
          fPreview(new SamplePreview),
          fPreviewLabel(new BStringView("previewLabel", "Select a sample")),
          fAdd(new BButton("add", "Add Sample", new BMessage(kAdd))),
          fSave(new BButton("save", "Save Dataset", new BMessage(kSave))),
          fChangeLabel(new BButton("changeLabel", "Change Label", new BMessage(kChangeLabel))),
          fReplace(new BButton("replace", "Replace Drawing", new BMessage(kReplace))),
          fDelete(new BButton("delete", "Delete Sample", new BMessage(kDelete)))
    {
        auto* open = new BButton("open", "Open Dataset…", new BMessage(kOpen));
        auto* clear = new BButton("clear", "Clear Drawing", new BMessage(kClear));
        auto* scroll = new BScrollView("sampleScroll", fList, 0, false, true);
        scroll->SetExplicitMinSize(BSize(145, 180));
        fFile->SetTruncation(B_TRUNCATE_MIDDLE);
        fStatus->SetTruncation(B_TRUNCATE_END);

        BLayoutBuilder::Group<>(this, B_VERTICAL)
            .SetInsets(B_USE_WINDOW_SPACING)
            .AddGroup(B_HORIZONTAL)
                .Add(open).Add(fFile, 1).Add(fState).Add(fSave)
            .End()
            .Add(fCounts)
            .AddGroup(B_HORIZONTAL)
                .AddGroup(B_VERTICAL)
                    .Add(new BStringView("drawingTitle", "Draw a digit"))
                    .Add(fCanvas)
                    .Add(fDigit)
                    .AddGroup(B_HORIZONTAL).Add(clear).AddGlue().Add(fAdd).End()
                    .AddGlue()
                .End()
                .AddGroup(B_VERTICAL)
                    .Add(new BStringView("samplesTitle", "Samples"))
                    .AddGroup(B_HORIZONTAL)
                        .Add(scroll, 1)
                        .AddGroup(B_VERTICAL).Add(fPreview).Add(fPreviewLabel).AddGlue().End()
                    .End()
                    .AddGroup(B_HORIZONTAL).Add(fEditDigit).Add(fChangeLabel).End()
                    .AddGroup(B_HORIZONTAL).Add(fReplace).Add(fDelete).End()
                .End()
            .End()
            .Add(fStatus);

        for (auto* button : {open, clear, fAdd, fSave, fChangeLabel, fReplace, fDelete})
            button->SetTarget(this);
        fList->SetTarget(this);
        fList->SetSelectionMessage(new BMessage(kSelect));
        SetDefaultButton(fAdd);

        std::string error;
        auto initial = ReadFile(path, true, error);
        if (initial)
            UseDataset(std::move(*initial));
        else {
            UpdateState();
            UpdateSelection();
            ShowStatus(error.c_str());
        }
    }

    ~DatasetWindow() override
    {
        ClearList();
    }

    bool QuitRequested() override
    {
        return CanLeave() && BWindow::QuitRequested();
    }

    void MessageReceived(BMessage* message) override
    {
        switch (message->what) {
            case kOpen: OpenPanel(); break;
            case B_REFS_RECEIVED: OpenSelectedFile(message); break;
            case kSave: SaveChanges(); break;
            case kAdd: AddSample(); break;
            case kClear:
                fCanvas->Clear();
                ShowStatus("Drawing cleared.");
                break;
            case kSelect: UpdateSelection(); break;
            case kChangeLabel: ChangeLabel(); break;
            case kReplace: ReplaceDrawing(); break;
            case kDelete: DeleteSample(); break;
            default: BWindow::MessageReceived(message);
        }
    }

private:
    struct Document {
        std::string path;
        std::vector<digits::Sample> samples;
        digits::DatasetRevision revision;
    };

    static std::optional<Document> ReadFile(const std::string& path, bool allowMissing,
        std::string& error)
    {
        std::error_code pathError;
        auto absolute = std::filesystem::absolute(path, pathError);
        if (!pathError)
            absolute = std::filesystem::weakly_canonical(absolute, pathError);
        if (pathError) {
            error = "Cannot resolve the dataset path.";
            return std::nullopt;
        }
        Document document;
        document.path = absolute.string();
        if (!digits::ReadEditableDataset(document.path, allowMissing, document.samples,
                document.revision, error)) {
            return std::nullopt;
        }
        return document;
    }

    void OpenPanel()
    {
        if (!fPanel) {
            BMessenger target(this);
            fPanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target, nullptr,
                B_FILE_NODE | B_SYMLINK_NODE, false);
            if (!fDocument.path.empty()) {
                const auto directory = std::filesystem::path(fDocument.path).parent_path();
                fPanel->SetPanelDirectory(directory.c_str());
            }
        }
        fPanel->Show();
    }

    void OpenSelectedFile(BMessage* message)
    {
        entry_ref ref;
        BPath path;
        if (message->FindRef("refs", &ref) != B_OK || path.SetTo(&ref) != B_OK) {
            ShowStatus("Could not resolve the selected file.");
            return;
        }

        std::string error;
        auto candidate = ReadFile(path.Path(), false, error);
        if (!candidate) {
            ShowStatus(error.c_str());
            return;
        }
        if (!CanLeave())
            return;

        // A Save decision may have changed the file selected in the panel.
        if (candidate->path == fDocument.path) {
            candidate = ReadFile(path.Path(), false, error);
            if (!candidate) {
                ShowStatus(error.c_str());
                return;
            }
        }
        UseDataset(std::move(*candidate));
    }

    void UseDataset(Document document)
    {
        fDocument = std::move(document);
        fDirty = false;
        fCanvas->Clear();
        ClearList();
        for (std::size_t i = 0; i < fDocument.samples.size(); ++i)
            fList->AddItem(new BStringItem(RowLabel(i).c_str()));

        const auto name = std::filesystem::path(fDocument.path).filename().string();
        fFile->SetText(name.c_str());
        fFile->SetToolTip(fDocument.path.c_str());
        UpdateState();
        UpdateSelection();
        ShowStatus(fDocument.revision.contents ? "Dataset opened." : "Draw a digit to add the first sample.");
    }

    void ClearList()
    {
        while (fList->CountItems() > 0)
            delete fList->RemoveItem(fList->CountItems() - 1);
    }

    void ShowStatus(const char* text)
    {
        fStatus->SetText(text);
        fStatus->SetToolTip(*text != '\0' ? text : nullptr);
    }

    void UpdateState()
    {
        std::array<std::size_t, digits::kLabelCount> counts{};
        for (const auto& sample : fDocument.samples)
            ++counts[sample.label];
        std::string summary = "Samples (" + std::to_string(fDocument.samples.size()) + ")    ";
        for (int label = 0; label < digits::kLabelCount; ++label)
            summary += std::to_string(label) + ": " + std::to_string(counts[label]) + "   ";
        fCounts->SetText(summary.c_str());
        fState->SetText(fDirty ? "Unsaved changes" : "");
        fSave->SetEnabled(fDirty);
        fAdd->SetEnabled(!fDocument.path.empty());
    }

    std::string RowLabel(std::size_t index) const
    {
        return std::to_string(index + 1) + "   Digit " + std::to_string(fDocument.samples[index].label);
    }

    std::optional<std::size_t> SelectedSample() const
    {
        const int32 index = fList->CurrentSelection();
        if (index < 0 || static_cast<std::size_t>(index) >= fDocument.samples.size())
            return std::nullopt;
        return static_cast<std::size_t>(index);
    }

    void UpdateSelection()
    {
        const auto index = SelectedSample();
        fEditDigit->SetEnabled(index.has_value());
        for (auto* button : {fChangeLabel, fReplace, fDelete})
            button->SetEnabled(index.has_value());
        if (index) {
            const auto& sample = fDocument.samples[*index];
            fEditDigit->Menu()->ItemAt(sample.label)->SetMarked(true);
            fPreview->SetPixels(&sample.pixels);
            fPreviewLabel->SetText(RowLabel(*index).c_str());
        } else {
            fPreview->SetPixels(nullptr);
            fPreviewLabel->SetText("Select a sample");
        }
    }

    void MarkChanged(const char* text)
    {
        fDirty = true;
        UpdateState();
        ShowStatus(text);
    }

    void AddSample()
    {
        if (!fAdd->IsEnabled())
            return;
        const auto pixels = fCanvas->Vectorize();
        if (!pixels) {
            ShowStatus("Draw a digit before adding a sample.");
            return;
        }
        const int label = SelectedIndex(fDigit);
        if (label < 0)
            return;

        fDocument.samples.push_back({label, *pixels});
        fList->AddItem(new BStringItem(RowLabel(fDocument.samples.size() - 1).c_str()));
        fCanvas->Clear();
        MarkChanged("Sample added. Save Dataset to write it to the CSV.");
    }

    void ChangeLabel()
    {
        const auto index = SelectedSample();
        const int label = SelectedIndex(fEditDigit);
        if (!index || label < 0 || fDocument.samples[*index].label == label)
            return;
        fDocument.samples[*index].label = label;
        static_cast<BStringItem*>(fList->ItemAt(*index))->SetText(RowLabel(*index).c_str());
        fList->InvalidateItem(*index);
        UpdateSelection();
        MarkChanged("Label changed.");
    }

    void ReplaceDrawing()
    {
        const auto index = SelectedSample();
        if (!index)
            return;
        const auto pixels = fCanvas->Vectorize();
        if (!pixels) {
            ShowStatus("Draw on the canvas before replacing a sample.");
            return;
        }
        fDocument.samples[*index].pixels = *pixels;
        fCanvas->Clear();
        UpdateSelection();
        MarkChanged("Drawing replaced. The sample kept its label.");
    }

    void DeleteSample()
    {
        const auto index = SelectedSample();
        if (!index)
            return;
        const auto prompt = "Delete sample " + std::to_string(*index + 1)
            + " (digit " + std::to_string(fDocument.samples[*index].label) + ")?";
        auto* alert = new BAlert("Delete sample", prompt.c_str(), "Cancel", "Delete",
            nullptr, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
        alert->SetShortcut(0, B_ESCAPE);
        if (alert->Go() != 1)
            return;

        fDocument.samples.erase(fDocument.samples.begin() + *index);
        delete fList->RemoveItem(static_cast<int32>(*index));
        for (std::size_t i = *index; i < fDocument.samples.size(); ++i)
            static_cast<BStringItem*>(fList->ItemAt(i))->SetText(RowLabel(i).c_str());
        fList->Invalidate();
        if (!fDocument.samples.empty())
            fList->Select(static_cast<int32>(std::min(*index, fDocument.samples.size() - 1)));
        UpdateSelection();
        MarkChanged("Sample deleted.");
    }

    bool SaveChanges()
    {
        if (!fDirty)
            return true;
        std::string error;
        if (!digits::SaveDataset(fDocument.path, fDocument.samples, fDocument.revision, error)) {
            ShowStatus(error.c_str());
            return false;
        }
        fDirty = false;
        UpdateState();
        ShowStatus(fCanvas->HasInk() ? "Dataset saved. The canvas still has an unadded drawing."
                                     : "Dataset saved.");
        return true;
    }

    bool CanLeave()
    {
        if (fCanvas->HasInk()) {
            auto* alert = new BAlert("Drawing on canvas",
                "The canvas still has a drawing. Go back to add it or replace a sample.",
                "Go Back", "Discard Drawing", nullptr, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
            alert->SetShortcut(0, B_ESCAPE);
            if (alert->Go() != 1)
                return false;
        }
        if (!fDirty)
            return true;

        auto* alert = new BAlert("Unsaved changes",
            "Save changes to the current dataset before leaving?",
            "Cancel", "Discard", "Save", B_WIDTH_AS_USUAL, B_WARNING_ALERT);
        alert->SetShortcut(0, B_ESCAPE);
        const int32 choice = alert->Go();
        return choice == 1 || (choice == 2 && SaveChanges());
    }

    Document fDocument;
    bool fDirty = false;
    DrawingView* fCanvas;
    BMenuField* fDigit;
    BMenuField* fEditDigit;
    BStringView* fFile;
    BStringView* fState;
    BStringView* fCounts;
    BStringView* fStatus;
    BListView* fList;
    SamplePreview* fPreview;
    BStringView* fPreviewLabel;
    BButton* fAdd;
    BButton* fSave;
    BButton* fChangeLabel;
    BButton* fReplace;
    BButton* fDelete;
    std::unique_ptr<BFilePanel> fPanel;
};

class DatasetApplication : public BApplication {
public:
    explicit DatasetApplication(const char* path)
        : BApplication("application/x-vnd.BTLHDH-DigitDatasetCreator"), fPath(path)
    {
    }

    void ReadyToRun() override
    {
        (new DatasetWindow(fPath))->Show();
    }

private:
    std::string fPath;
};

} // namespace

int main(int argc, char** argv)
{
    DatasetApplication app(argc > 1 ? argv[1] : digits::kDefaultDataset);
    app.Run();
}

// SPDX-License-Identifier: MIT
#include "AboutWindow.h"
#include "Deck.h"

#include <Alert.h>
#include <Application.h>
#include <Button.h>
#include <CheckBox.h>
#include <Entry.h>
#include <FilePanel.h>
#include <Font.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <Window.h>
#include <LayoutBuilder.h>

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

constexpr const char* kSignature = "application/x-vnd.sikosis-Manabu";
enum : uint32 {
	kOpen = 'open', kNew = 'newd', kCreate = 'mkdk', kDeck = 'deck', kPile = 'pile',
	kReverse = 'flip', kAnswer = 'ansr', kRename = 'rnme', kAdd = 'addc',
	kEdit = 'edit', kSave = 'save', kCancel = 'cncl', kAbout = 'info'
};

class StudyWindow : public BWindow {
public:
	StudyWindow();
	void MessageReceived(BMessage* message) override;

private:
	void OpenRefs(const BMessage& message);
	void AddDeck(manabu::Deck deck);
	void StartPile();
	void ShowCard();
	void SubmitAnswer();
	void BeginEdit(uint32 action);
	void FinishEdit();
	void EndEdit();
	manabu::Deck* SelectedDeck();
	std::size_t CurrentCard() const;

	std::vector<manabu::Deck> fDecks;
	std::vector<std::size_t> fQueue;
	std::size_t fPosition = 0;
	int fPile = manabu::kPileCount;
	uint32 fAction = 0;
	int32 fEditorDeck = -1;
	std::size_t fEditingCard = manabu::kEndOfPile;
	BListView* fList;
	BMenuField* fPileField;
	BCheckBox* fReverse;
	BTextView* fPrompt;
	BTextControl* fAnswer;
	BStringView* fProgress;
	BTextView* fFeedback;
	BButton* fSubmit;
	BButton* fRename;
	BButton* fAdd;
	BButton* fEdit;
	BStringView* fEditorTitle;
	BTextView* fFront;
	BTextView* fBack;
	BTextView* fExample;
	BButton* fSave;
	BButton* fCancel;
	std::unique_ptr<BFilePanel> fOpenPanel;
	std::unique_ptr<BFilePanel> fNewPanel;
};

BScrollView* TextArea(const char* name, BTextView*& editor, float height, bool editable) {
	editor = new BTextView(name);
	editor->MakeEditable(editable);
	editor->SetStylable(false);
	auto scroll = new BScrollView(name, editor, 0, false, true, B_FANCY_BORDER);
	scroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, height));
	return scroll;
}
//---------------------------------------------------------------------------------------------------------------------------------//


StudyWindow::StudyWindow()
	: BWindow(BRect(100, 100, 890, 680), "Manabu", B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE) {
	auto menuBar = new BMenuBar("Menu bar");
	auto file = new BMenu("File");
	file->AddItem(new BMenuItem("New deck…", new BMessage(kNew), 'N'));
	file->AddItem(new BMenuItem("Open decks…", new BMessage(kOpen), 'O'));
	file->AddSeparatorItem();
	file->AddItem(new BMenuItem("Quit", new BMessage(B_QUIT_REQUESTED), 'Q'));
	menuBar->AddItem(file);
	auto help = new BMenu("Help");
	help->AddItem(new BMenuItem("About Manabu", new BMessage(kAbout)));
	menuBar->AddItem(help);

	fList = new BListView("Decks");
	fList->SetSelectionMessage(new BMessage(kDeck));
	auto listScroll = new BScrollView("Deck list", fList, 0, false, true, B_FANCY_BORDER);
	listScroll->SetExplicitMinSize(BSize(175, B_SIZE_UNSET));

	auto piles = new BPopUpMenu("Piles");
	for (int pile = 1; pile <= manabu::kPileCount; ++pile) {
		auto message = new BMessage(kPile);
		message->AddInt32("pile", pile);
		auto item = new BMenuItem(std::to_string(pile).c_str(), message);
		piles->AddItem(item);
		item->SetMarked(pile == fPile);
	}
	fPileField = new BMenuField("Pile", "Pile", piles);
	fReverse = new BCheckBox("Reverse sides", new BMessage(kReverse));
	fProgress = new BStringView("Progress", "");
	auto prompt = TextArea("Prompt", fPrompt, 72, false);
	BFont promptFont(be_bold_font);
	promptFont.SetSize(23);
	fPrompt->SetFontAndColor(&promptFont);
	fAnswer = new BTextControl("Answer", "", new BMessage(kAnswer));
	fSubmit = new BButton("Check answer", new BMessage(kAnswer));
	auto feedback = TextArea("Feedback", fFeedback, 58, false);

	fRename = new BButton("Rename deck…", new BMessage(kRename));
	fAdd = new BButton("Add card…", new BMessage(kAdd));
	fEdit = new BButton("Edit current card…", new BMessage(kEdit));
	fEditorTitle = new BStringView("Editor", "Card editor");
	auto front = TextArea("Front", fFront, 32, true);
	auto back = TextArea("Back", fBack, 32, true);
	auto example = TextArea("Example", fExample, 32, true);
	fSave = new BButton("Save", new BMessage(kSave));
	fCancel = new BButton("Cancel", new BMessage(kCancel));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(new BStringView("Deck title", "Open decks"))
				.Add(listScroll)
			.End()
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
					.Add(fPileField)
					.Add(fReverse)
					.AddGlue()
					.Add(fProgress)
				.End()
				.Add(prompt, 2)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.Add(fAnswer)
					.Add(fSubmit)
				.End()
				.Add(feedback, 1)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.Add(fRename).Add(fAdd).Add(fEdit).AddGlue()
				.End()
				.Add(fEditorTitle)
				.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
					.Add(new BStringView("Front label", "Front / name"), 0, 0)
					.Add(front, 1, 0)
					.Add(new BStringView("Back label", "Back"), 0, 1)
					.Add(back, 1, 1)
					.Add(new BStringView("Example label", "Example"), 0, 2)
					.Add(example, 1, 2)
				.End()
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.AddGlue().Add(fCancel).Add(fSave)
				.End()
			.End()
		.End();
	EndEdit();
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::MessageReceived(BMessage* message) {
	try {
		switch (message->what) {
			case kOpen: {
				BMessenger target(this);
				if (!fOpenPanel)
					fOpenPanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target, nullptr,
						B_FILE_NODE, true);
				fOpenPanel->Show();
				break;
			}
			case kNew: {
				BMessenger target(this);
				BMessage create(kCreate);
				if (!fNewPanel) {
					fNewPanel = std::make_unique<BFilePanel>(B_SAVE_PANEL, &target, nullptr,
						B_FILE_NODE, false, &create);
					fNewPanel->SetSaveText("New deck.dkf");
				}
				fNewPanel->Show();
				break;
			}
			case B_REFS_RECEIVED:
				OpenRefs(*message);
				break;
			case kCreate: {
				entry_ref directory;
				const char* filename = nullptr;
				if (message->FindRef("directory", &directory) != B_OK
					|| message->FindString("name", &filename) != B_OK)
					throw std::runtime_error("Could not read the selected deck path.");
				std::string name(filename);
				if (name.size() >= 4 && name.compare(name.size() - 4, 4, ".dkf") == 0)
					name.resize(name.size() - 4);
				BPath path(&directory);
				if (path.InitCheck() != B_OK || path.Append(filename) != B_OK)
					throw std::runtime_error("Could not open the destination directory.");
				manabu::Deck deck(path.Path());
				deck.Create(name);
				AddDeck(std::move(deck));
				break;
			}
			case kDeck:
				StartPile();
				break;
			case kPile:
				if (message->FindInt32("pile", &fPile) == B_OK)
					StartPile();
				break;
			case kReverse:
				fFeedback->SetText("");
				ShowCard();
				break;
			case kAnswer:
				SubmitAnswer();
				break;
			case kRename:
			case kAdd:
			case kEdit:
				BeginEdit(message->what);
				break;
			case kSave:
				FinishEdit();
				break;
			case kCancel:
				EndEdit();
				break;
			case kAbout:
				be_app->PostMessage(B_ABOUT_REQUESTED);
				break;
			default:
				BWindow::MessageReceived(message);
				break;
		}
	} catch (const std::exception& error) {
		(new BAlert("Manabu", error.what(), "Close", nullptr, nullptr,
			B_WIDTH_AS_USUAL, B_STOP_ALERT))->Go(nullptr);
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::OpenRefs(const BMessage& message) {
	std::string errors;
	entry_ref ref;
	for (int32 index = 0; message.FindRef("refs", index, &ref) == B_OK; ++index) {
		try {
			BEntry entry(&ref, true);
			BPath path;
			if (entry.GetPath(&path) != B_OK)
				throw std::runtime_error("Could not resolve the deck path.");
			manabu::Deck deck(path.Path());
			deck.Load();
			AddDeck(std::move(deck));
		} catch (const std::exception& error) {
			errors += std::string(ref.name) + ": " + error.what() + "\n";
		}
	}
	if (!errors.empty())
		throw std::runtime_error(errors);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::AddDeck(manabu::Deck deck) {
	for (std::size_t index = 0; index < fDecks.size(); ++index) {
		if (fDecks[index].Path() == deck.Path()) {
			if (fEditorDeck == static_cast<int32>(index))
				throw std::runtime_error("Save or cancel the card editor before reopening this deck.");
			fDecks[index] = std::move(deck);
			static_cast<BStringItem*>(fList->ItemAt(static_cast<int32>(index)))
				->SetText(fDecks[index].Name().c_str());
			fList->InvalidateItem(static_cast<int32>(index));
			fList->Select(static_cast<int32>(index));
			StartPile();
			return;
		}
	}
	fList->AddItem(new BStringItem(deck.Name().c_str()));
	fDecks.push_back(std::move(deck));
	fList->Select(fList->CountItems() - 1);
}
//---------------------------------------------------------------------------------------------------------------------------------//


manabu::Deck* StudyWindow::SelectedDeck() {
	const int32 index = fList->CurrentSelection();
	return index >= 0 ? &fDecks[static_cast<std::size_t>(index)] : nullptr;
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::size_t StudyWindow::CurrentCard() const {
	return fPosition < fQueue.size() ? fQueue[fPosition] : manabu::kEndOfPile;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::StartPile() {
	auto deck = SelectedDeck();
	fQueue = deck ? deck->Pile(fPile) : std::vector<std::size_t>();
	fPosition = 0;
	fFeedback->SetText("");
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::ShowCard() {
	auto deck = SelectedDeck();
	const auto index = CurrentCard();
	const bool available = deck && index != manabu::kEndOfPile;
	const bool reviewing = available && fAction == 0;
	fAnswer->SetText("");
	fAnswer->SetEnabled(reviewing);
	fSubmit->SetEnabled(reviewing);
	fSubmit->MakeDefault(reviewing);
	fPileField->SetEnabled(deck && fAction == 0);
	fReverse->SetEnabled(deck && fAction == 0);
	fRename->SetEnabled(deck && fAction == 0);
	fAdd->SetEnabled(deck && fAction == 0);
	fEdit->SetEnabled(reviewing);
	if (available) {
		const auto& card = deck->Cards()[index];
		fPrompt->SetText((fReverse->Value() == B_CONTROL_ON ? card.back : card.front).c_str());
		const auto progress = std::to_string(fPosition + 1) + " / " + std::to_string(fQueue.size());
		fProgress->SetText(progress.c_str());
	} else {
		fProgress->SetText("");
		fPrompt->SetText(!deck ? "Open or create a deck to get started."
			: fQueue.empty() ? "This pile is empty."
			: "Pile complete. Choose a pile to keep studying.");
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::SubmitAnswer() {
	auto deck = SelectedDeck();
	const auto index = CurrentCard();
	if (!deck || index == manabu::kEndOfPile || fAction != 0)
		return;
	const auto card = deck->Cards()[index];
	const bool reversed = fReverse->Value() == B_CONTROL_ON;
	const bool correct = deck->Answer(index, fAnswer->Text(), reversed);
	std::string result = correct ? "Correct." : "Incorrect. Answer: " + (reversed ? card.front : card.back);
	result += "\nMoved to pile " + std::to_string(deck->Cards()[index].pile) + ".";
	if (!card.example.empty())
		result += "\nExample: " + card.example;
	fFeedback->SetText(result.c_str());
	++fPosition;
	ShowCard();
	if (fAnswer->IsEnabled())
		fAnswer->MakeFocus();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::BeginEdit(uint32 action) {
	auto deck = SelectedDeck();
	if (!deck || fAction != 0 || (action == kEdit && CurrentCard() == manabu::kEndOfPile))
		return;
	fAction = action;
	fEditorDeck = fList->CurrentSelection();
	fEditingCard = CurrentCard();
	const char* operation = action == kRename ? "Rename deck" : action == kAdd ? "Add card" : "Edit card";
	fEditorTitle->SetText((std::string(operation) + " — " + deck->Name()).c_str());
	if (action == kRename) {
		fFront->SetText(deck->Name().c_str());
	} else if (action == kEdit) {
		const auto& card = deck->Cards()[fEditingCard];
		fFront->SetText(card.front.c_str());
		fBack->SetText(card.back.c_str());
		fExample->SetText(card.example.c_str());
	}
	fFront->MakeEditable(true);
	fBack->MakeEditable(action != kRename);
	fExample->MakeEditable(action != kRename);
	fSave->SetEnabled(true);
	fCancel->SetEnabled(true);
	ShowCard();
	fFront->MakeFocus();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::FinishEdit() {
	if (fAction == 0)
		return;
	auto& deck = fDecks[static_cast<std::size_t>(fEditorDeck)];
	const auto action = fAction;
	const auto index = fEditorDeck;
	if (action == kRename) {
		deck.Rename(fFront->Text());
		static_cast<BStringItem*>(fList->ItemAt(index))->SetText(deck.Name().c_str());
		fList->InvalidateItem(index);
	} else {
		manabu::Card card{"", fFront->Text(), fBack->Text(), fExample->Text()};
		if (action == kAdd)
			deck.Add(std::move(card));
		else
			deck.Edit(fEditingCard, std::move(card));
	}
	EndEdit();
	if (action == kAdd && index == fList->CurrentSelection())
		StartPile();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::EndEdit() {
	fAction = 0;
	fEditorDeck = -1;
	fEditingCard = manabu::kEndOfPile;
	fEditorTitle->SetText("Card editor");
	for (auto field : {fFront, fBack, fExample}) {
		field->SetText("");
		field->MakeEditable(false);
	}
	fSave->SetEnabled(false);
	fCancel->SetEnabled(false);
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


class ManabuApp : public BApplication {
public:
	ManabuApp() : BApplication(kSignature) {
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void ReadyToRun() override {
		auto window = new StudyWindow();
		fWindow = BMessenger(window);
		window->Show();
		if (fPending.HasRef("refs"))
			fWindow.SendMessage(&fPending);
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void AboutRequested() override {
		(new AboutWindow("v" MANABU_VERSION))->Show();
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void RefsReceived(BMessage* message) override {
		if (fWindow.IsValid()) {
			fWindow.SendMessage(message);
			return;
		}
		entry_ref ref;
		for (int32 index = 0; message->FindRef("refs", index, &ref) == B_OK; ++index)
			fPending.AddRef("refs", &ref);
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void ArgvReceived(int32 argc, char** argv) override {
		BMessage message(B_REFS_RECEIVED);
		for (int32 index = 1; index < argc; ++index) {
			entry_ref ref;
			if (get_ref_for_path(argv[index], &ref) == B_OK)
				message.AddRef("refs", &ref);
		}
		RefsReceived(&message);
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


private:
	BMessenger fWindow;
	BMessage fPending{B_REFS_RECEIVED};
};

}

int main() {
	ManabuApp app;
	app.Run();
	return 0;
}
//---------------------------------------------------------------------------------------------------------------------------------//



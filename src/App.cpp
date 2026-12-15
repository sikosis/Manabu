// SPDX-License-Identifier: MIT
#include "AboutWindow.h"
#include "Deck.h"

#include <Alert.h>
#include <Application.h>
#include <Bitmap.h>
#include <Box.h>
#include <Button.h>
#include <CheckBox.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <FilePanel.h>
#include <Font.h>
#include <GroupView.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Path.h>
#include <Roster.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <TranslationUtils.h>
#include <Window.h>
#include <LayoutBuilder.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

constexpr const char* kSignature = "application/x-vnd.sikosis-Manabu";
enum : uint32 {
	kOpen = 'open', kNew = 'newd', kCreate = 'mkdk', kDeck = 'deck', kBox = 'sbox',
	kReverse = 'flip', kAnswer = 'ansr', kRename = 'rnme', kAdd = 'addc',
	kEdit = 'edit', kSave = 'save', kCancel = 'cncl', kAbout = 'info',
	kReveal = 'rvle', kCorrect = 'crct', kAgain = 'rtry', kNext = 'next',
	kFrontImage = 'fimg', kBackImage = 'bimg', kImagePicked = 'imgp'
};

class CardImage : public BView {
public:
	CardImage() : BView("Card image", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE) {
		SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
		SetExplicitPreferredSize(BSize(220, 140));
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	bool SetImage(const std::string& path) {
		fBitmap.reset(path.empty() ? nullptr : BTranslationUtils::GetBitmapFile(path.c_str()));
		Invalidate();
		return path.empty() || fBitmap != nullptr;
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void Draw(BRect) override {
		if (!fBitmap)
			return;
		const auto source = fBitmap->Bounds();
		const auto bounds = Bounds().InsetByCopy(8, 8);
		if (!bounds.IsValid())
			return;
		const float scale = std::min(bounds.Width() / (source.Width() + 1),
			bounds.Height() / (source.Height() + 1));
		const float width = (source.Width() + 1) * scale;
		const float height = (source.Height() + 1) * scale;
		const float left = bounds.left + (bounds.Width() - width) / 2;
		const float top = bounds.top + (bounds.Height() - height) / 2;
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		DrawBitmap(fBitmap.get(), source, BRect(left, top, left + width, top + height));
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


private:
	std::unique_ptr<BBitmap> fBitmap;
};


std::string ImagePath(const manabu::Deck& deck, const std::string& image) {
	if (image.empty())
		return {};
	return (std::filesystem::path(deck.Path()).parent_path() / image).string();
}
//---------------------------------------------------------------------------------------------------------------------------------//


class StudyWindow : public BWindow {
public:
	explicit StudyWindow(const entry_ref& panelDirectory);
	void MessageReceived(BMessage* message) override;
	bool QuitRequested() override;

private:
	void OpenRefs(const BMessage& message);
	void AddDeck(manabu::Deck deck);
	void SetBox(int box);
	void StartBox();
	void UpdateDeckLabel(int32 index);
	void UpdateBoxes(const manabu::Deck* deck);
	void ShowCard();
	void RecordAnswer(uint32 action);
	void ChooseImage(bool back);
	void SetImageRef(const BMessage& message);
	void BeginEdit(uint32 action);
	void FinishEdit();
	void EndEdit();
	manabu::Deck* SelectedDeck();
	std::size_t CurrentCard() const;

	std::vector<manabu::Deck> fDecks;
	std::vector<std::size_t> fQueue;
	std::size_t fPosition = 0;
	int fBox = 1;
	int32 fReviewDeck = -1;
	bool fRevealed = false;
	bool fGraded = false;
	int32 fEditGeneration = 0;
	uint32 fAction = 0;
	int32 fEditorDeck = -1;
	std::size_t fEditingCard = manabu::kEndOfBox;
	BListView* fList;
	std::array<BButton*, manabu::kBoxCount> fBoxes{};
	entry_ref fPanelDirectory;
	BCheckBox* fReverse;
	BStringView* fCardSide;
	BTextView* fPrompt;
	CardImage* fImage;
	BTextControl* fAnswer;
	BStringView* fProgress;
	BTextView* fFeedback;
	BButton* fSubmit;
	BButton* fReveal;
	BButton* fCorrect;
	BButton* fAgain;
	BButton* fNext;
	BButton* fRename;
	BButton* fAdd;
	BButton* fEdit;
	BGroupView* fEditor;
	BStringView* fEditorTitle;
	BTextView* fFront;
	BTextView* fBack;
	BTextView* fExample;
	BTextControl* fFrontImage;
	BTextControl* fBackImage;
	BButton* fBrowseFront;
	BButton* fBrowseBack;
	BButton* fSave;
	BButton* fCancel;
	std::unique_ptr<BFilePanel> fOpenPanel;
	std::unique_ptr<BFilePanel> fNewPanel;
	std::unique_ptr<BFilePanel> fImagePanel;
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


StudyWindow::StudyWindow(const entry_ref& panelDirectory)
	: BWindow(BRect(100, 100, 890, 680), "Manabu", B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fPanelDirectory(panelDirectory) {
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

	BLayoutBuilder::Group<> boxes(B_HORIZONTAL, B_USE_SMALL_SPACING);
	for (int box = 1; box <= manabu::kBoxCount; ++box) {
		auto message = new BMessage(kBox);
		message->AddInt32("box", box);
		auto button = new BButton("Review box", "", message);
		fBoxes[box - 1] = button;
		boxes.Add(button);
	}
	fReverse = new BCheckBox("Reverse sides", new BMessage(kReverse));
	fProgress = new BStringView("Progress", "");
	auto prompt = TextArea("Prompt", fPrompt, 120, false);
	fPrompt->SetAlignment(B_ALIGN_CENTER);
	fCardSide = new BStringView("Card side", "");
	fCardSide->SetFont(be_bold_font);
	fImage = new CardImage();
	auto card = new BBox("Flashcard", B_WILL_DRAW | B_FRAME_EVENTS, B_FANCY_BORDER);
	card->SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	BLayoutBuilder::Group<>(card, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(fCardSide)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(prompt)
			.Add(fImage)
		.End();
	BFont promptFont(be_bold_font);
	promptFont.SetSize(23);
	fPrompt->SetFontAndColor(&promptFont);
	fAnswer = new BTextControl("Answer", "", new BMessage(kAnswer));
	fSubmit = new BButton("Check", new BMessage(kAnswer));
	fReveal = new BButton("Flip card", new BMessage(kReveal));
	fAgain = new BButton("Again", new BMessage(kAgain));
	fCorrect = new BButton("Correct", new BMessage(kCorrect));
	fNext = new BButton("Next card", new BMessage(kNext));
	auto feedback = TextArea("Feedback", fFeedback, 58, false);

	fRename = new BButton("Rename deck…", new BMessage(kRename));
	fAdd = new BButton("Add card…", new BMessage(kAdd));
	fEdit = new BButton("Edit current card…", new BMessage(kEdit));
	fEditorTitle = new BStringView("Editor", "Card editor");
	auto front = TextArea("Front", fFront, 32, true);
	auto back = TextArea("Back", fBack, 32, true);
	auto example = TextArea("Example", fExample, 32, true);
	fFrontImage = new BTextControl("Front image path", nullptr, "", nullptr);
	fBackImage = new BTextControl("Back image path", nullptr, "", nullptr);
	fBrowseFront = new BButton("Browse…", new BMessage(kFrontImage));
	fBrowseBack = new BButton("Browse…", new BMessage(kBackImage));
	fSave = new BButton("Save card", new BMessage(kSave));
	fCancel = new BButton("Cancel", new BMessage(kCancel));

	fEditor = new BGroupView("Editor", B_VERTICAL, B_USE_SMALL_SPACING);
	BLayoutBuilder::Group<>(fEditor)
		.Add(fEditorTitle)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.Add(new BStringView("Front label", "Front / name"), 0, 0)
			.Add(front, 1, 0)
			.Add(new BStringView("Back label", "Back"), 0, 1)
			.Add(back, 1, 1)
			.Add(new BStringView("Example label", "Example"), 0, 2)
			.Add(example, 1, 2)
			.Add(new BStringView("Front image label", "Front image"), 0, 3)
			.Add(fFrontImage, 1, 3)
			.Add(fBrowseFront, 2, 3)
			.Add(new BStringView("Back image label", "Back image"), 0, 4)
			.Add(fBackImage, 1, 4)
			.Add(fBrowseBack, 2, 4)
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.AddGlue().Add(fCancel).Add(fSave)
		.End();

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
					.Add(fReverse)
					.AddGlue()
					.Add(fProgress)
				.End()
				.Add(boxes.View())
				.Add(card, 2)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.Add(fAnswer)
					.Add(fSubmit)
					.Add(fReveal)
				.End()
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.AddGlue().Add(fAgain).Add(fCorrect).Add(fNext)
				.End()
				.Add(feedback, 1)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.Add(fRename).Add(fAdd).Add(fEdit).AddGlue()
				.End()
				.Add(fEditor)
			.End()
		.End();
	EndEdit();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::MessageReceived(BMessage* message) {
	try {
		switch (message->what) {
			case kOpen: {
				BMessenger target(this);
				if (!fOpenPanel)
					fOpenPanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target,
						fPanelDirectory.name ? &fPanelDirectory : nullptr, B_FILE_NODE, true);
				fOpenPanel->Show();
				break;
			}
			case kNew: {
				BMessenger target(this);
				BMessage create(kCreate);
				if (!fNewPanel) {
					fNewPanel = std::make_unique<BFilePanel>(B_SAVE_PANEL, &target,
						fPanelDirectory.name ? &fPanelDirectory : nullptr, B_FILE_NODE, false, &create);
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
				if (fReviewDeck != fList->CurrentSelection())
					SetBox(1);
				break;
			case kBox: {
				int32 box;
				if (message->FindInt32("box", &box) == B_OK && fAction == 0
					&& box >= 1 && box <= manabu::kBoxCount)
					SetBox(box);
				break;
			}
			case kReverse:
				if (fAction == 0 && !fGraded) {
					fRevealed = false;
					fAnswer->SetText("");
					ShowCard();
				}
				break;
			case kAnswer:
			case kAgain:
			case kCorrect:
				RecordAnswer(message->what);
				break;
			case kReveal:
				if (fAction == 0 && CurrentCard() != manabu::kEndOfBox && !fGraded) {
					fRevealed = !fRevealed;
					ShowCard();
				}
				break;
			case kNext:
				if (fAction == 0 && fGraded) {
					++fPosition;
					fRevealed = false;
					fGraded = false;
					fFeedback->SetText("");
					ShowCard();
					if (fAnswer->IsEnabled())
						fAnswer->MakeFocus();
				}
				break;
			case kFrontImage:
			case kBackImage:
				ChooseImage(message->what == kBackImage);
				break;
			case kImagePicked:
				SetImageRef(*message);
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


bool StudyWindow::QuitRequested() {
	if (fAction == 0)
		return true;

	auto alert = new BAlert("Unsaved changes", "Save your changes before closing Manabu?",
		"Keep editing", "Discard", "Save");
	alert->SetShortcut(0, B_ESCAPE);
	const int32 choice = alert->Go();
	if (choice == 1)
		return true;
	if (choice == 2) {
		// Use the normal save handler so errors leave the editor open.
		BMessage save(kSave);
		MessageReceived(&save);
		return fAction == 0;
	}
	return false;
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
	int32 index = 0;
	while (index < fList->CountItems() && fDecks[index].Path() != deck.Path())
		++index;
	if (fEditorDeck == index)
		throw std::runtime_error("Save or cancel the card editor before reopening this deck.");
	if (index == fList->CountItems()) {
		fDecks.push_back(std::move(deck));
		fList->AddItem(new BStringItem(""));
	} else {
		fDecks[index] = std::move(deck);
	}
	UpdateDeckLabel(index);
	fList->Select(index);
	SetBox(1);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::UpdateDeckLabel(int32 index) {
	const auto& deck = fDecks[index];
	const auto label = deck.Name() + " (" + std::to_string(deck.Cards().size()) + ")";
	static_cast<BStringItem*>(fList->ItemAt(index))->SetText(label.c_str());
	fList->InvalidateItem(index);
}
//---------------------------------------------------------------------------------------------------------------------------------//


manabu::Deck* StudyWindow::SelectedDeck() {
	const int32 index = fList->CurrentSelection();
	return index >= 0 ? &fDecks[static_cast<std::size_t>(index)] : nullptr;
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::size_t StudyWindow::CurrentCard() const {
	return fPosition < fQueue.size() ? fQueue[fPosition] : manabu::kEndOfBox;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::UpdateBoxes(const manabu::Deck* deck) {
	std::array<std::size_t, manabu::kBoxCount> counts{};
	if (deck) {
		for (const auto& card : deck->Cards())
			++counts[card.box - 1];
	}
	for (int index = 0; index < manabu::kBoxCount; ++index) {
		const auto label = "Box " + std::to_string(index + 1) + " (" + std::to_string(counts[index]) + ")";
		fBoxes[index]->SetLabel(label.c_str());
		fBoxes[index]->SetFont(index + 1 == fBox ? be_bold_font : be_plain_font);
		fBoxes[index]->SetEnabled(deck && fAction == 0);
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::SetBox(int box) {
	fBox = box;
	StartBox();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::StartBox() {
	auto deck = SelectedDeck();
	fReviewDeck = fList->CurrentSelection();
	fQueue = deck ? deck->Box(fBox) : std::vector<std::size_t>();
	fPosition = 0;
	fRevealed = false;
	fGraded = false;
	fAnswer->SetText("");
	fFeedback->SetText("");
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::ShowCard() {
	auto deck = SelectedDeck();
	const auto index = CurrentCard();
	const bool available = deck && fReviewDeck == fList->CurrentSelection()
		&& index != manabu::kEndOfBox;
	const bool reviewing = available && fAction == 0;
	const bool reversed = fReverse->Value() == B_CONTROL_ON;
	bool canType = false;
	std::string image;
	std::string caption;
	if (available) {
		const auto& card = deck->Cards()[index];
		const bool showBack = reversed != fRevealed;
		const auto& answer = reversed ? card.front : card.back;
		canType = reviewing && !fRevealed && answer.find_first_not_of(" \r\n\t") != std::string::npos;
		caption = showBack ? card.back : card.front;
		image = ImagePath(*deck, showBack ? card.backImage : card.frontImage);
		if (showBack && fRevealed && !card.example.empty()) {
			if (!caption.empty())
				caption += "\n\n";
			caption += card.example;
		}
		fCardSide->SetText(showBack ? "Back" : "Front");
		const auto progress = std::to_string(fPosition + 1) + " / " + std::to_string(fQueue.size());
		fProgress->SetText(progress.c_str());
	} else {
		fProgress->SetText("");
		fCardSide->SetText("Flashcard");
		caption = !deck ? "Open or create a deck to get started."
			: fQueue.empty() ? "This box is empty." : "Box complete. Choose a box to keep studying.";
	}
	const bool hasImage = !image.empty() && fImage->SetImage(image);
	if (!image.empty() && !hasImage)
		caption += "\nImage unavailable: " + image;
	if (hasImage && fImage->IsHidden())
		fImage->Show();
	else if (!hasImage && !fImage->IsHidden())
		fImage->Hide();
	if (image.empty())
		fImage->SetImage({});
	fPrompt->SetText(caption.c_str());
	fAnswer->SetEnabled(canType);
	fSubmit->SetEnabled(canType);
	fSubmit->MakeDefault(canType);
	fReveal->SetEnabled(reviewing && !fGraded);
	fReveal->SetLabel(fRevealed ? "Show prompt" : "Flip card");
	fAgain->SetEnabled(reviewing && fRevealed && !fGraded);
	fCorrect->SetEnabled(reviewing && fRevealed && !fGraded);
	fNext->SetEnabled(reviewing && fGraded);
	UpdateBoxes(deck);
	fReverse->SetEnabled(deck && fAction == 0 && !fGraded);
	fRename->SetEnabled(deck && fAction == 0);
	fAdd->SetEnabled(deck && fAction == 0);
	fEdit->SetEnabled(reviewing);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::RecordAnswer(uint32 action) {
	auto deck = SelectedDeck();
	const auto index = CurrentCard();
	if (!deck || fReviewDeck != fList->CurrentSelection() || index == manabu::kEndOfBox
		|| fAction != 0 || fGraded)
		return;
	bool correct;
	if (action == kAnswer) {
		if (!fSubmit->IsEnabled())
			return;
		correct = deck->Answer(index, fAnswer->Text(), fReverse->Value() == B_CONTROL_ON);
	} else {
		if (!fRevealed)
			return;
		correct = action == kCorrect;
		deck->Grade(index, correct);
	}
	std::string result = correct ? "Correct." : "Review again.";
	result += " Saved to Box " + std::to_string(deck->Cards()[index].box) + ".";
	fFeedback->SetText(result.c_str());
	fRevealed = true;
	fGraded = true;
	ShowCard();
	fNext->MakeFocus();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::ChooseImage(bool back) {
	if (fAction != kAdd && fAction != kEdit)
		return;
	BMessenger target(this);
	BMessage selected(kImagePicked);
	selected.AddBool("back", back);
	selected.AddInt32("editor", fEditGeneration);
	if (!fImagePanel)
		fImagePanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target,
			fPanelDirectory.name ? &fPanelDirectory : nullptr, B_FILE_NODE, false);
	if (fImagePanel->IsShowing())
		return;
	fImagePanel->SetMessage(&selected);
	fImagePanel->Show();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::SetImageRef(const BMessage& message) {
	entry_ref ref;
	int32 editor;
	bool back;
	if ((fAction != kAdd && fAction != kEdit) || message.FindInt32("editor", &editor) != B_OK
		|| editor != fEditGeneration || message.FindBool("back", &back) != B_OK
		|| message.FindRef("refs", &ref) != B_OK)
		return;
	BEntry entry(&ref, true);
	BPath path;
	if (entry.GetPath(&path) != B_OK)
		throw std::runtime_error("Could not resolve the image path.");
	std::unique_ptr<BBitmap> image(BTranslationUtils::GetBitmapFile(path.Path()));
	if (!image)
		throw std::runtime_error("Haiku could not open that image.");
	const std::filesystem::path absolute(path.Path());
	const auto folder = std::filesystem::path(fDecks[fEditorDeck].Path()).parent_path();
	const auto relative = absolute.lexically_relative(folder);
	const auto chosen = !relative.empty() && *relative.begin() != ".." ? relative : absolute;
	(back ? fBackImage : fFrontImage)->SetText(chosen.c_str());
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::BeginEdit(uint32 action) {
	auto deck = SelectedDeck();
	if (!deck || fAction != 0 || (action == kEdit
		&& (fReviewDeck != fList->CurrentSelection() || CurrentCard() == manabu::kEndOfBox)))
		return;
	++fEditGeneration;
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
		fFrontImage->SetText(card.frontImage.c_str());
		fBackImage->SetText(card.backImage.c_str());
	}
	fEditor->Show();
	fFront->MakeEditable(true);
	fBack->MakeEditable(action != kRename);
	fExample->MakeEditable(action != kRename);
	for (auto field : {fFrontImage, fBackImage})
		field->SetEnabled(action != kRename);
	fBrowseFront->SetEnabled(action != kRename);
	fBrowseBack->SetEnabled(action != kRename);
	fSave->SetLabel(action == kRename ? "Save name" : "Save card");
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
	} else {
		manabu::Card card{"", fFront->Text(), fBack->Text(), fExample->Text()};
		card.frontImage = fFrontImage->Text();
		card.backImage = fBackImage->Text();
		if (action == kAdd)
			deck.Add(std::move(card));
		else
			deck.Edit(fEditingCard, std::move(card));
	}
	UpdateDeckLabel(index);
	EndEdit();
	if (action == kAdd) {
		fList->Select(index);
		SetBox(1);
		std::rotate(fQueue.begin(), fQueue.end() - 1, fQueue.end());
		ShowCard();
	}
	std::string saved = action == kRename ? "Deck name saved: " : "Card saved: ";
	saved += deck.Path();
	fFeedback->SetText(saved.c_str());
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::EndEdit() {
	fAction = 0;
	fEditorDeck = -1;
	fEditingCard = manabu::kEndOfBox;
	if (!fEditor->IsHidden())
		fEditor->Hide();
	for (auto field : {fFront, fBack, fExample}) {
		field->SetText("");
		field->MakeEditable(false);
	}
	for (auto field : {fFrontImage, fBackImage}) {
		field->SetText("");
		field->SetEnabled(false);
	}
	fBrowseFront->SetEnabled(false);
	fBrowseBack->SetEnabled(false);
	fSave->SetEnabled(false);
	fCancel->SetEnabled(false);
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


entry_ref ProjectDirectory() {
	entry_ref directory;
	std::error_code error;
	const auto workingDirectory = std::filesystem::current_path(error);
	BPath home;
	const bool atHome = find_directory(B_USER_DIRECTORY, &home) == B_OK
		&& workingDirectory == home.Path();
	if (!error && !atHome && workingDirectory != workingDirectory.root_path()
		&& get_ref_for_path(workingDirectory.c_str(), &directory) == B_OK)
		return directory;

	app_info info;
	if (be_app->GetAppInfo(&info) == B_OK) {
		BEntry executable(&info.ref);
		BEntry parent;
		if (executable.GetParent(&parent) == B_OK && parent.GetRef(&directory) == B_OK)
			return directory;
	}
	if (!error)
		get_ref_for_path(workingDirectory.c_str(), &directory);
	return directory;
}
//---------------------------------------------------------------------------------------------------------------------------------//


class ManabuApp : public BApplication {
public:
	ManabuApp() : BApplication(kSignature) {
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	void ReadyToRun() override {
		auto window = new StudyWindow(ProjectDirectory());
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



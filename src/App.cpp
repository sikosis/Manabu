// SPDX-License-Identifier: MIT
#include "AboutWindow.h"
#include "Deck.h"
#include "EditorWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Bitmap.h>
#include <Box.h>
#include <Button.h>
#include <CheckBox.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <File.h>
#include <FilePanel.h>
#include <Font.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <OS.h>
#include <Path.h>
#include <Roster.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <TranslationUtils.h>
#include <Window.h>
#include <image.h>
#include <LayoutBuilder.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

extern char** environ;

namespace {

constexpr const char* kSignature = "application/x-vnd.sikosis-Manabu";
constexpr int32 kRecentDeckLimit = 5;
enum : uint32 {
	kOpen = 'open', kOpenRecent = 'reop', kRestoreDeck = 'rest', kNew = 'newd', kCreate = 'mkdk', kDeck = 'deck', kBox = 'sbox',
	kReverse = 'flip', kAnswer = 'ansr', kEditDeck = 'edkd', kAdd = 'addc',
	kEdit = 'edit', kAbout = 'info',
	kReveal = 'rvle', kCorrect = 'crct', kAgain = 'rtry', kNext = 'next'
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


status_t RecentDeckSettingsPath(BPath& path) {
	const status_t result = find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	return result == B_OK ? path.Append("Manabu_recent_decks") : result;
}
//---------------------------------------------------------------------------------------------------------------------------------//


enum class StatusTone { Info, Success, Review, Error };

class StudyWindow : public BWindow {
public:
	explicit StudyWindow(const entry_ref& panelDirectory);
	void MessageReceived(BMessage* message) override;
	bool QuitRequested() override;

private:
	void OpenRefs(const BMessage& message);
	void OpenDeck(const char* path);
	void LoadRecentDecks();
	bool SaveRecentDecks();
	void UpdateRecentMenu();
	void AddDeck(manabu::Deck deck);
	void SetBox(int box);
	void StartBox();
	void UpdateDeckLabel(int32 index);
	void UpdateBoxes(const manabu::Deck* deck);
	void ShowCard();
	void RecordAnswer(uint32 action);
	void BeginEdit(uint32 action);
	void FinishEdit(BMessage& request);
	void TrashDeck(BMessage& request);
	void SetStatus(const std::string& text, StatusTone tone = StatusTone::Info);
	void EndEdit();
	manabu::Deck* SelectedDeck();
	std::size_t CurrentCard() const;

	std::vector<manabu::Deck> fDecks;
	std::vector<std::string> fRecentDecks;
	std::vector<std::size_t> fQueue;
	std::size_t fPosition = 0;
	int fBox = 1;
	int32 fReviewDeck = -1;
	bool fRevealed = false;
	bool fGraded = false;
	uint32 fAction = 0;
	int32 fEditorDeck = -1;
	std::size_t fEditingCard = manabu::kEndOfBox;
	BListView* fList;
	BMenu* fRecentMenu;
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
	BButton* fEditDeck;
	BButton* fAdd;
	BButton* fEdit;
	std::unique_ptr<BFilePanel> fOpenPanel;
	std::unique_ptr<BFilePanel> fNewPanel;
};

BScrollView* TextArea(const char* name, BTextView*& editor, float height) {
	editor = new BTextView(name);
	editor->MakeEditable(false);
	editor->SetStylable(false);
	auto scroll = new BScrollView(name, editor, 0, false, true, B_FANCY_BORDER);
	scroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, height));
	return scroll;
}
//---------------------------------------------------------------------------------------------------------------------------------//


StudyWindow::StudyWindow(const entry_ref& panelDirectory)
	: BWindow(BRect(100, 100, 890, 620), "Manabu", B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fPanelDirectory(panelDirectory) {
	auto menuBar = new BMenuBar("Menu bar");
	auto file = new BMenu("File");
	file->AddItem(new BMenuItem("New deck…", new BMessage(kNew), 'N'));
	file->AddItem(new BMenuItem("Open decks…", new BMessage(kOpen), 'O'));
	fRecentMenu = new BMenu("Open Recent");
	file->AddItem(fRecentMenu);
	LoadRecentDecks();
	UpdateRecentMenu();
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
	auto prompt = TextArea("Prompt", fPrompt, 120);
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
	auto feedback = TextArea("Feedback", fFeedback, 48);
	fFeedback->SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);

	fEditDeck = new BButton("Edit Deck…", new BMessage(kEditDeck));
	fAdd = new BButton("Add card…", new BMessage(kAdd));
	fEdit = new BButton("Edit current card…", new BMessage(kEdit));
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
					.Add(fEditDeck).Add(fAdd).Add(fEdit).AddGlue()
				.End()
			.End()
		.End();
	ShowCard();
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
			case kOpenRecent: {
				const char* path;
				if (message->FindString("path", &path) == B_OK)
					OpenDeck(path);
				break;
			}
			case kRestoreDeck:
				if (fDecks.empty() && !fRecentDecks.empty()) {
					try {
						OpenDeck(fRecentDecks.front().c_str());
					} catch (const std::exception& error) {
						SetStatus(std::string("Could not reopen the last deck. ") + error.what(),
							StatusTone::Error);
					}
				}
				break;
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
					fAnswer->SetText("");
					SetStatus(fPosition == fQueue.size() ? "Box review complete." : "");
					ShowCard();
					if (fAnswer->IsEnabled())
						fAnswer->MakeFocus();
				}
				break;
			case kEditDeck:
			case kAdd:
			case kEdit:
				BeginEdit(message->what);
				break;
			case EditorWindow::kSaveRequest:
				FinishEdit(*message);
				break;
			case EditorWindow::kTrashRequest:
				TrashDeck(*message);
				break;
			case EditorWindow::kClosed:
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
		SetStatus(error.what(), StatusTone::Error);
		(new BAlert("Manabu", error.what(), "Close", nullptr, nullptr,
			B_WIDTH_AS_USUAL, B_STOP_ALERT))->Go(nullptr);
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool StudyWindow::QuitRequested() {
	return fAction == 0;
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
			OpenDeck(path.Path());
		} catch (const std::exception& error) {
			errors += std::string(ref.name) + ": " + error.what() + "\n";
		}
	}
	if (!errors.empty())
		throw std::runtime_error(errors);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::OpenDeck(const char* path) {
	manabu::Deck deck(path);
	deck.Load();
	AddDeck(std::move(deck));
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::LoadRecentDecks() {
	BPath path;
	if (RecentDeckSettingsPath(path) != B_OK)
		return;
	BFile file(path.Path(), B_READ_ONLY);
	BMessage settings;
	off_t size = 0;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size > 65536
		|| settings.Unflatten(&file) != B_OK)
		return;
	for (int32 index = 0; index < kRecentDeckLimit; ++index) {
		const char* deckPath;
		if (settings.FindString("deck", index, &deckPath) != B_OK)
			break;
		if (deckPath[0] == '/' && std::find(fRecentDecks.begin(), fRecentDecks.end(), deckPath)
			== fRecentDecks.end())
			fRecentDecks.emplace_back(deckPath);
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool StudyWindow::SaveRecentDecks() {
	BPath path;
	if (RecentDeckSettingsPath(path) != B_OK)
		return false;
	BMessage settings;
	for (const auto& deckPath : fRecentDecks) {
		if (settings.AddString("deck", deckPath.c_str()) != B_OK)
			return false;
	}

	std::string temporary = std::string(path.Path()) + ".XXXXXX";
	const int fd = mkstemp(temporary.data());
	if (fd < 0)
		return false;
	close(fd);
	BFile file(temporary.c_str(), B_WRITE_ONLY);
	const bool written = file.InitCheck() == B_OK && settings.Flatten(&file) == B_OK
		&& file.Sync() == B_OK;
	file.Unset();
	BEntry staged(temporary.c_str());
	if (written && staged.Rename(path.Path(), true) == B_OK)
		return true;
	staged.Remove();
	return false;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::UpdateRecentMenu() {
	fRecentMenu->RemoveItems(0, fRecentMenu->CountItems(), true);
	for (const auto& path : fRecentDecks) {
		const auto filename = std::filesystem::path(path).filename();
		const auto sameFilename = std::count_if(fRecentDecks.begin(), fRecentDecks.end(),
			[&](const auto& other) { return std::filesystem::path(other).filename() == filename; });
		const auto label = sameFilename > 1 ? path : filename.string();
		auto message = new BMessage(kOpenRecent);
		message->AddString("path", path.c_str());
		fRecentMenu->AddItem(new BMenuItem(label.c_str(), message));
	}
	fRecentMenu->SetEnabled(!fRecentDecks.empty());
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
	const auto& opened = fDecks[index];
	const auto previous = std::find(fRecentDecks.begin(), fRecentDecks.end(), opened.Path());
	if (fRecentDecks.empty() || previous != fRecentDecks.begin()) {
		if (previous != fRecentDecks.end())
			fRecentDecks.erase(previous);
		fRecentDecks.insert(fRecentDecks.begin(), opened.Path());
		if (fRecentDecks.size() > kRecentDeckLimit)
			fRecentDecks.pop_back();
		UpdateRecentMenu();
		if (!SaveRecentDecks()) {
			SetStatus("Opened " + opened.Name() + ". Could not save recent decks.", StatusTone::Error);
			return;
		}
	}
	SetStatus("Opened " + opened.Name() + ".");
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
	SetStatus("");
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
	fEditDeck->SetEnabled(deck && fAction == 0);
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
	SetStatus(result, correct ? StatusTone::Success : StatusTone::Review);
	fRevealed = true;
	fGraded = true;
	ShowCard();
	fNext->MakeFocus();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::BeginEdit(uint32 action) {
	auto deck = SelectedDeck();
	if (!deck || fAction != 0 || (action == kEdit
		&& (fReviewDeck != fList->CurrentSelection() || CurrentCard() == manabu::kEndOfBox)))
		return;
	const auto mode = action == kEditDeck ? EditorWindow::Mode::EditDeck
		: action == kAdd ? EditorWindow::Mode::AddCard : EditorWindow::Mode::EditCard;
	auto editor = new EditorWindow(mode, *deck, CurrentCard(), fPanelDirectory, BMessenger(this));
	fAction = action;
	fEditorDeck = fList->CurrentSelection();
	fEditingCard = CurrentCard();
	ShowCard();
	editor->Show();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::FinishEdit(BMessage& request) {
	BMessage reply(EditorWindow::kSaveReply);
	try {
		if (fAction == 0)
			throw std::runtime_error("This editor is no longer active.");
		auto& deck = fDecks[static_cast<std::size_t>(fEditorDeck)];
		if (fAction == kEditDeck) {
			const char* name = nullptr;
			if (request.FindString("name", &name) != B_OK)
				throw std::runtime_error("Could not read the deck name.");
			deck.Rename(name);
		} else {
			const char* front = nullptr;
			const char* back = nullptr;
			const char* example = nullptr;
			const char* frontImage = nullptr;
			const char* backImage = nullptr;
			if (request.FindString("front", &front) != B_OK || request.FindString("back", &back) != B_OK
				|| request.FindString("example", &example) != B_OK
				|| request.FindString("front image", &frontImage) != B_OK
				|| request.FindString("back image", &backImage) != B_OK)
				throw std::runtime_error("Could not read the card changes.");
			manabu::Card card{"", front, back, example};
			card.frontImage = frontImage;
			card.backImage = backImage;
			if (fAction == kAdd)
				deck.Add(std::move(card));
			else
				deck.Edit(fEditingCard, std::move(card));
		}
		UpdateDeckLabel(fEditorDeck);
		if (fAction == kAdd) {
			fList->Select(fEditorDeck);
			SetBox(1);
			std::rotate(fQueue.begin(), fQueue.end() - 1, fQueue.end());
		}
		ShowCard();
		const std::string saved = fAction == kEditDeck ? "Deck name saved: " : "Card saved: ";
		SetStatus(saved + deck.Path(), StatusTone::Success);
	} catch (const std::exception& error) {
		reply.AddString("error", error.what());
		SetStatus(error.what(), StatusTone::Error);
	}
	request.SendReply(&reply);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::TrashDeck(BMessage& request) {
	BMessage reply(EditorWindow::kSaveReply);
	try {
		if (fAction != kEditDeck || fEditorDeck < 0)
			throw std::runtime_error("This deck editor is no longer active.");
		const int32 index = fEditorDeck;
		const auto& deck = fDecks[static_cast<std::size_t>(index)];
		const auto moved = "Moved “" + deck.Name() + "” to the Trash.";
		struct stat file{};
		if (lstat(deck.Path().c_str(), &file) != 0 || !S_ISREG(file.st_mode))
			throw std::runtime_error("The deck file is missing or has been replaced.");

		// Haiku's trash command records the original location for Tracker's Restore action.
		const char* args[] = {"/boot/system/bin/trash", deck.Path().c_str(), nullptr};
		std::vector<const char*> environment;
		for (auto variable = environ; *variable; ++variable)
			environment.push_back(*variable);
		environment.push_back(nullptr);
		const thread_id job = load_image(2, args, environment.data());
		if (job < B_OK)
			throw std::runtime_error(std::string("Could not start Haiku’s trash command: ") + strerror(job));
		status_t result = resume_thread(job);
		if (result != B_OK)
			throw std::runtime_error(std::string("Could not run Haiku’s trash command: ") + strerror(result));
		status_t exitCode = B_ERROR;
		do {
			result = wait_for_thread(job, &exitCode);
		} while (result == B_INTERRUPTED);
		if (result != B_OK || exitCode != 0 || lstat(deck.Path().c_str(), &file) == 0 || errno != ENOENT)
			throw std::runtime_error("Haiku could not move the deck to the Trash.");

		const auto recent = std::find(fRecentDecks.begin(), fRecentDecks.end(), deck.Path());
		if (recent != fRecentDecks.end()) {
			fRecentDecks.erase(recent);
			UpdateRecentMenu();
		}
		delete fList->RemoveItem(index);
		fDecks.erase(fDecks.begin() + index);
		fEditorDeck = -1;
		if (!fDecks.empty())
			fList->Select(std::min(index, fList->CountItems() - 1));
		SetBox(1);
		if (SaveRecentDecks())
			SetStatus(moved, StatusTone::Success);
		else
			SetStatus(moved + " Could not save recent decks.", StatusTone::Error);
	} catch (const std::exception& error) {
		reply.AddString("error", error.what());
		SetStatus(error.what(), StatusTone::Error);
	}
	request.SendReply(&reply);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::EndEdit() {
	fAction = 0;
	fEditorDeck = -1;
	fEditingCard = manabu::kEndOfBox;
	ShowCard();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void StudyWindow::SetStatus(const std::string& text, StatusTone tone) {
	const auto background = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	const bool dark = (299 * background.red + 587 * background.green + 114 * background.blue) < 140000;
	rgb_color colour = ui_color(B_DOCUMENT_TEXT_COLOR);
	switch (tone) {
		case StatusTone::Success:
			colour = dark ? make_color(126, 225, 167) : make_color(0, 99, 59);
			break;
		case StatusTone::Review:
			colour = dark ? make_color(255, 196, 115) : make_color(130, 70, 0);
			break;
		case StatusTone::Error:
			colour = dark ? make_color(255, 151, 157) : make_color(158, 29, 40);
			break;
		case StatusTone::Info:
			colour = dark ? make_color(153, 204, 255) : make_color(21, 76, 135);
			break;
	}
	fFeedback->SetText(text.c_str());
	fFeedback->SetFontAndColor(be_bold_font, B_FONT_ALL, &colour);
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
		else if (!fHasLaunchPaths)
			fWindow.SendMessage(kRestoreDeck);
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
		fHasLaunchPaths = argc > 1;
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
	bool fHasLaunchPaths = false;
	BMessage fPending{B_REFS_RECEIVED};
};

}

int main() {
	ManabuApp app;
	app.Run();
	return 0;
}
//---------------------------------------------------------------------------------------------------------------------------------//



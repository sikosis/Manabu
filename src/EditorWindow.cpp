// SPDX-License-Identifier: MIT
#include "EditorWindow.h"

#include <Alert.h>
#include <Bitmap.h>
#include <Button.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <NodeInfo.h>
#include <Path.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <TranslationUtils.h>
#include <LayoutBuilder.h>

#include <filesystem>

namespace {

constexpr uint32 kSave = 'save';
constexpr uint32 kInsertArrow = 'arrw';
constexpr uint32 kTrash = 'tred';
constexpr uint32 kFrontImage = 'fimg';
constexpr uint32 kBackImage = 'bimg';
constexpr uint32 kImagePicked = 'imgp';

const char* EditorTitle(EditorWindow::Mode mode) {
	switch (mode) {
		case EditorWindow::Mode::AddCard: return "Add card";
		case EditorWindow::Mode::EditCard: return "Edit card";
		case EditorWindow::Mode::EditDeck: return "Edit Deck";
	}
	return "Editor";
}
//---------------------------------------------------------------------------------------------------------------------------------//


void SetTrashIcon(BButton& button) {
	BPath path;
	entry_ref ref;
	BBitmap icon(BRect(0, 0, 15, 15), B_RGBA32);
	if (find_directory(B_TRASH_DIRECTORY, &path) == B_OK
		&& get_ref_for_path(path.Path(), &ref) == B_OK && icon.InitCheck() == B_OK
		&& BNodeInfo::GetTrackerIcon(&ref, &icon, B_MINI_ICON) == B_OK)
		button.SetIcon(&icon);
	else
		button.SetLabel("🗑 Move to Trash…");
}
//---------------------------------------------------------------------------------------------------------------------------------//


BScrollView* EditorField(const char* name, const std::string& value, BTextView*& field) {
	field = new BTextView(name);
	field->SetStylable(false);
	field->SetText(value.c_str());
	auto scroll = new BScrollView(name, field, 0, false, true, B_FANCY_BORDER);
	scroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, 52));
	return scroll;
}
//---------------------------------------------------------------------------------------------------------------------------------//


}

EditorWindow::EditorWindow(Mode mode, const manabu::Deck& deck, std::size_t index,
	const entry_ref& panelDirectory, const BMessenger& owner)
	: BWindow(BRect(0, 0, 530, mode == Mode::EditDeck ? 154 : 410), EditorTitle(mode),
		B_TITLED_WINDOW_LOOK, B_MODAL_APP_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fMode(mode),
	fOwner(owner),
	fPanelDirectory(panelDirectory),
	fDeckPath(deck.Path()),
	fOriginalName(deck.Name()),
	fOriginalCard(mode == Mode::EditCard ? deck.Cards().at(index) : manabu::Card{}) {
	const bool editingDeck = mode == Mode::EditDeck;
	fSave = new BButton(editingDeck ? "Save name" : "Save card", new BMessage(kSave));
	auto cancel = new BButton("Cancel", new BMessage(B_QUIT_REQUESTED));
	BLayoutBuilder::Group<> layout(this, B_VERTICAL, B_USE_DEFAULT_SPACING);
	layout.SetInsets(B_USE_WINDOW_INSETS);
	if (editingDeck) {
		fName = new BTextControl("Deck name", fOriginalName.c_str(), new BMessage(kSave));
		fArrow = new BButton("Insert →", new BMessage(kInsertArrow));
		fArrow->SetToolTip("Insert a right arrow in the deck name");
		fTrash = new BButton("Move to Trash…", new BMessage(kTrash));
		SetTrashIcon(*fTrash);
		layout.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING).Add(fName).Add(fArrow).End()
			.AddGlue();
		fName->MakeFocus();
	} else {
		auto front = EditorField("Front", fOriginalCard.front, fFront);
		auto back = EditorField("Back", fOriginalCard.back, fBack);
		auto example = EditorField("Example", fOriginalCard.example, fExample);
		fFrontImage = new BTextControl("Front image path", nullptr, fOriginalCard.frontImage.c_str(), nullptr);
		fBackImage = new BTextControl("Back image path", nullptr, fOriginalCard.backImage.c_str(), nullptr);
		layout.Add(new BStringView("Deck", fOriginalName.c_str()))
			.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
				.Add(new BStringView("Front label", "Front"), 0, 0)
				.Add(front, 1, 0, 2)
				.Add(new BStringView("Front image label", "Front image"), 0, 1)
				.Add(fFrontImage, 1, 1)
				.Add(new BButton("Browse…", new BMessage(kFrontImage)), 2, 1)
				.Add(new BStringView("Back label", "Back"), 0, 2)
				.Add(back, 1, 2, 2)
				.Add(new BStringView("Back image label", "Back image"), 0, 3)
				.Add(fBackImage, 1, 3)
				.Add(new BButton("Browse…", new BMessage(kBackImage)), 2, 3)
				.Add(new BStringView("Example label", "Example"), 0, 4)
				.Add(example, 1, 4, 2)
			.End();
		fFront->MakeFocus();
	}
	auto buttons = layout.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING);
	if (fTrash)
		buttons.Add(fTrash);
	buttons.AddGlue().Add(cancel).Add(fSave);
	fSave->MakeDefault(true);
	CenterOnScreen();
}
//---------------------------------------------------------------------------------------------------------------------------------//


EditorWindow::~EditorWindow() {
	fOwner.SendMessage(kClosed);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::MessageReceived(BMessage* message) {
	switch (message->what) {
		case kSave:
			Save();
			break;
		case kInsertArrow:
			if (!fSaving && !fSaved)
				InsertArrow();
			break;
		case kTrash:
			if (!fSaving && !fSaved)
				ConfirmTrash();
			break;
		case kSaveReply: {
			fSaving = false;
			const char* error = nullptr;
			if (message->FindString("error", &error) == B_OK) {
				SetFieldsEnabled(true);
				ShowError(error);
			} else {
				fSaved = true;
				PostMessage(B_QUIT_REQUESTED);
			}
			break;
		}
		case kFrontImage:
		case kBackImage:
			if (!fSaving && !fSaved)
				ChooseImage(message->what == kBackImage);
			break;
		case kImagePicked:
			if (!fSaving && !fSaved)
				ApplyImage(*message);
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool EditorWindow::QuitRequested() {
	if (fSaving)
		return false;
	if (fSaved || !HasChanges())
		return true;
	auto alert = new BAlert("Unsaved changes", "Save your changes before closing the editor?",
		"Keep editing", "Discard", "Save");
	alert->SetShortcut(0, B_ESCAPE);
	switch (alert->Go()) {
		case 1: return true;
		case 2: Save(); break;
	}
	return false;
}
//---------------------------------------------------------------------------------------------------------------------------------//


manabu::Card EditorWindow::DraftCard() const {
	manabu::Card card{"", fFront->Text(), fBack->Text(), fExample->Text()};
	card.frontImage = fFrontImage->Text();
	card.backImage = fBackImage->Text();
	return card;
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool EditorWindow::HasChanges() const {
	if (fMode == Mode::EditDeck)
		return fOriginalName != fName->Text();
	const auto card = DraftCard();
	return card.front != fOriginalCard.front || card.back != fOriginalCard.back
		|| card.example != fOriginalCard.example || card.frontImage != fOriginalCard.frontImage
		|| card.backImage != fOriginalCard.backImage;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::Save() {
	if (fSaving || fSaved)
		return;
	BMessage message(kSaveRequest);
	status_t result;
	if (fMode == Mode::EditDeck) {
		result = message.AddString("name", fName->Text());
	} else {
		const auto card = DraftCard();
		result = message.AddString("front", card.front.c_str());
		if (result == B_OK)
			result = message.AddString("back", card.back.c_str());
		if (result == B_OK)
			result = message.AddString("example", card.example.c_str());
		if (result == B_OK)
			result = message.AddString("front image", card.frontImage.c_str());
		if (result == B_OK)
			result = message.AddString("back image", card.backImage.c_str());
	}
	if (result != B_OK || fOwner.SendMessage(&message, BMessenger(this)) != B_OK) {
		ShowError("Could not send the changes to the study window.");
		return;
	}
	fSaving = true;
	SetFieldsEnabled(false);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::InsertArrow() {
	if (!fName)
		return;
	auto field = fName->TextView();
	constexpr char arrow[] = "→";
	int32 start, end;
	field->GetSelection(&start, &end);
	field->Delete(start, end);
	field->Insert(start, arrow, sizeof(arrow) - 1);
	const int32 cursor = start + sizeof(arrow) - 1;
	field->Select(cursor, cursor);
	field->MakeFocus();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::ConfirmTrash() {
	if (fMode != Mode::EditDeck)
		return;
	const auto text = "Move “" + fOriginalName + "” to the Trash?\n\n" + fDeckPath;
	auto confirm = new BAlert("Move deck to Trash", text.c_str(), "Cancel", "Move to Trash",
		nullptr, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	confirm->SetShortcut(0, B_ESCAPE);
	confirm->ButtonAt(0)->MakeDefault(true);
	if (confirm->Go() != 1)
		return;
	BMessage message(kTrashRequest);
	if (fOwner.SendMessage(&message, BMessenger(this)) != B_OK) {
		ShowError("Could not send the Trash request to the study window.");
		return;
	}
	fSaving = true;
	SetFieldsEnabled(false);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::SetFieldsEnabled(bool enabled) {
	fSave->SetEnabled(enabled);
	if (fMode == Mode::EditDeck) {
		fName->SetEnabled(enabled);
		fArrow->SetEnabled(enabled);
		fTrash->SetEnabled(enabled);
	} else {
		for (auto field : {fFront, fBack, fExample})
			field->MakeEditable(enabled);
		fFrontImage->SetEnabled(enabled);
		fBackImage->SetEnabled(enabled);
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::ChooseImage(bool back) {
	BMessenger target(this);
	BMessage selected(kImagePicked);
	selected.AddBool("back", back);
	if (!fImagePanel) {
		fImagePanel = std::make_unique<BFilePanel>(B_OPEN_PANEL, &target,
			fPanelDirectory.name ? &fPanelDirectory : nullptr, B_FILE_NODE, false,
			&selected, nullptr, true);
	}
	if (!fImagePanel->IsShowing())
		fImagePanel->SetMessage(&selected);
	fImagePanel->Show();
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::ApplyImage(const BMessage& message) {
	entry_ref ref;
	bool back;
	if (message.FindBool("back", &back) != B_OK || message.FindRef("refs", &ref) != B_OK)
		return;
	BEntry entry(&ref, true);
	BPath path;
	if (entry.GetPath(&path) != B_OK) {
		ShowError("Could not resolve the image path.");
		return;
	}
	std::unique_ptr<BBitmap> image(BTranslationUtils::GetBitmapFile(path.Path()));
	if (!image) {
		ShowError("Haiku could not open that image.");
		return;
	}
	const std::filesystem::path absolute(path.Path());
	const auto folder = std::filesystem::path(fDeckPath).parent_path();
	const auto relative = absolute.lexically_relative(folder);
	const auto chosen = !relative.empty() && *relative.begin() != ".." ? relative : absolute;
	(back ? fBackImage : fFrontImage)->SetText(chosen.c_str());
}
//---------------------------------------------------------------------------------------------------------------------------------//


void EditorWindow::ShowError(const char* text) {
	(new BAlert(Title(), text, "Close", nullptr, nullptr,
		B_WIDTH_AS_USUAL, B_STOP_ALERT))->Go(nullptr);
}
//---------------------------------------------------------------------------------------------------------------------------------//



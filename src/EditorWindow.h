// SPDX-License-Identifier: MIT
#pragma once

#include "Deck.h"

#include <Entry.h>
#include <Messenger.h>
#include <Window.h>

#include <memory>

class BButton;
class BFilePanel;
class BTextControl;
class BTextView;

class EditorWindow : public BWindow {
public:
	enum class Mode { AddCard, EditCard, EditDeck };
	static constexpr uint32 kSaveRequest = 'esrq';
	static constexpr uint32 kSaveReply = 'esrp';
	static constexpr uint32 kTrashRequest = 'etrq';
	static constexpr uint32 kClosed = 'ecls';

	EditorWindow(Mode mode, const manabu::Deck& deck, std::size_t index,
		const entry_ref& panelDirectory, const BMessenger& owner);
	~EditorWindow() override;
	void MessageReceived(BMessage* message) override;
	bool QuitRequested() override;

private:
	manabu::Card DraftCard() const;
	bool HasChanges() const;
	void Save();
	void InsertArrow();
	void ConfirmTrash();
	void SetFieldsEnabled(bool enabled);
	void ChooseImage(bool back);
	void ApplyImage(const BMessage& message);
	void ShowError(const char* text);

	Mode fMode;
	BMessenger fOwner;
	entry_ref fPanelDirectory;
	std::string fDeckPath;
	std::string fOriginalName;
	manabu::Card fOriginalCard;
	BTextControl* fName = nullptr;
	BTextView* fFront = nullptr;
	BTextView* fBack = nullptr;
	BTextView* fExample = nullptr;
	BTextControl* fFrontImage = nullptr;
	BTextControl* fBackImage = nullptr;
	BButton* fSave = nullptr;
	BButton* fArrow = nullptr;
	BButton* fTrash = nullptr;
	std::unique_ptr<BFilePanel> fImagePanel;
	bool fSaving = false;
	bool fSaved = false;
};

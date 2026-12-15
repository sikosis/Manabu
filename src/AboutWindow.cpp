// SPDX-License-Identifier: MIT
#include "AboutWindow.h"

#include <Application.h>
#include <Bitmap.h>
#include <Button.h>
#include <Font.h>
#include <IconUtils.h>
#include <Mime.h>
#include <Resources.h>
#include <Roster.h>
#include <String.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TabView.h>
#include <LayoutBuilder.h>

namespace {

constexpr char kProjectUrl[] = "https://github.com/sikosis/Manabu";
constexpr char kLicenceUrl[] = "https://github.com/sikosis/Manabu/blob/main/LICENSE";
constexpr char kLeitnerBookUrl[] = "https://kansalliskirjasto.finna.fi/Record/vaari.2621038";
constexpr float kIconSize = 64;


class LogoView : public BView {
public:
	LogoView() : BView("application icon", B_WILL_DRAW),
		fIcon(BRect(0, 0, kIconSize - 1, kIconSize - 1), B_RGBA32) {
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		SetExplicitMinSize(BSize(kIconSize, kIconSize));
		SetExplicitMaxSize(BSize(kIconSize, kIconSize));
		SetExplicitAlignment(BAlignment(B_ALIGN_LEFT, B_ALIGN_TOP));

		BResources* resources = BApplication::AppResources();
		if (resources != nullptr && fIcon.InitCheck() == B_OK) {
			size_t size = 0;
			const auto* data = static_cast<const uint8*>(
				resources->LoadResource(B_VECTOR_ICON_TYPE, "BEOS:ICON", &size));
			fHasIcon = data != nullptr
				&& BIconUtils::GetVectorIcon(data, size, &fIcon) == B_OK;
		}
	}
//---------------------------------------------------------------------------------------------------------------------------------//


	void Draw(BRect) override {
		if (fHasIcon) {
			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			DrawBitmap(&fIcon, BPoint(0, 0));
		}
	}
//---------------------------------------------------------------------------------------------------------------------------------//


private:
	BBitmap fIcon;
	bool fHasIcon = false;
};


class LinkView : public BStringView {
public:
	LinkView(const char* name, const char* label, const char* url)
		: BStringView(name, label), fUrl(url) {
		SetToolTip(url);
		BFont font;
		GetFont(&font);
		font.SetFace(font.Face() | B_UNDERSCORE_FACE);
		SetFont(&font);
	}
//---------------------------------------------------------------------------------------------------------------------------------//


	void AttachedToWindow() override {
		BStringView::AttachedToWindow();
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		const rgb_color background = ui_color(B_PANEL_BACKGROUND_COLOR);
		const int luminance = (299 * background.red + 587 * background.green
			+ 114 * background.blue) / 1000;
		SetHighColor(luminance < 128 ? make_color(105, 190, 255) : make_color(0, 76, 168));
	}
//---------------------------------------------------------------------------------------------------------------------------------//


	void MouseDown(BPoint) override {
		const char* arguments[] = {fUrl};
		be_roster->Launch("text/html", 1, arguments);
	}
//---------------------------------------------------------------------------------------------------------------------------------//


private:
	const char* fUrl;
};


BStringView* Heading(const char* name, const char* text) {
	auto* heading = new BStringView(name, text);
	heading->SetFont(be_bold_font);
	return heading;
}
//---------------------------------------------------------------------------------------------------------------------------------//


BView* CreateCreditsView() {
	auto* view = new BView("Credits", B_WILL_DRAW);
	view->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	BLayoutBuilder::Group<>(view, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(Heading("current code", "Updated: Sikosis + Codex AI"))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading("original project", "Original Manabu"))
		.Add(new BStringView("original author", "Bryce Groff"))
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(Heading("study method", "Leitner system"))
		.Add(new BStringView("method author", "Developed by Sebastian Leitner and described in"))
		.Add(new BStringView("book title", "So lernt man lernen (Herder, 1972)"))
		.Add(new LinkView("book reference", kLeitnerBookUrl, kLeitnerBookUrl))
		.AddGlue();
	return view;
}
//---------------------------------------------------------------------------------------------------------------------------------//


BView* CreateLicencesView() {
	auto* view = new BView("Licences", B_WILL_DRAW);
	view->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	BLayoutBuilder::Group<>(view, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(Heading("licence heading", "Manabu"))
		.Add(new BStringView("original copyright", "© 2010 Bryce Groff"))
		.Add(new BStringView("current copyright", "© 2026 Sikosis + Codex AI"))
		.Add(new LinkView("mit link", "MIT License", kLicenceUrl))
		.AddGlue();
	return view;
}
//---------------------------------------------------------------------------------------------------------------------------------//


} // namespace


AboutWindow::AboutWindow(const char* version)
	: BWindow(BRect(0, 0, 560, 440), "About Manabu", B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE) {
	auto* title = new BStringView("title", "Manabu");
	BFont titleFont(*be_bold_font);
	titleFont.SetSize(be_plain_font->Size() * 1.8f);
	title->SetFont(&titleFont);

	auto* tabs = new BTabView("about tabs", B_WIDTH_FROM_LABEL);
	auto* credits = CreateCreditsView();
	tabs->AddTab(credits);
	tabs->AddTab(CreateLicencesView());
	const BSize creditsSize = credits->MinSize();
	tabs->SetExplicitMinSize(BSize(creditsSize.width + 16,
		creditsSize.height + tabs->TabHeight() + 16));

	auto* closeButton = new BButton("close", "Close", new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.Add(new LogoView(), 0.0f)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(title)
				.Add(new BStringView("version", version))
				.Add(new BStringView("description", "Leitner flashcards for Haiku."))
				.Add(new LinkView("source link", kProjectUrl, kProjectUrl))
				.AddGlue()
			.End()
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(tabs)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(closeButton)
		.End();

	closeButton->MakeDefault(true);
	CenterOnScreen();
}
//---------------------------------------------------------------------------------------------------------------------------------//



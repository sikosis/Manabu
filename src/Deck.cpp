// SPDX-License-Identifier: MIT
#include "Deck.h"

#include <libxml/parser.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace manabu {
namespace {

using Document = std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)>;
constexpr std::size_t kMaxDeckSize = 16 * 1024 * 1024;

[[noreturn]] void FileError(const std::string& path) {
	throw std::system_error(errno, std::generic_category(), path);
}
//---------------------------------------------------------------------------------------------------------------------------------//


class File {
public:
	explicit File(int fd) : fFD(fd) {
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	~File() {
		if (fFD >= 0)
			close(fFD);
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


	int Get() const {
		return fFD;
	}
	//---------------------------------------------------------------------------------------------------------------------------------//


private:
	int fFD;
};

std::string ReadDeck(const std::string& path) {
	std::ifstream input(path, std::ios::binary);
	if (!input)
		FileError(path);

	std::string data;
	char block[8192];
	while (input.read(block, sizeof(block)) || input.gcount() > 0) {
		data.append(block, static_cast<std::size_t>(input.gcount()));
		if (data.size() > kMaxDeckSize)
			throw std::runtime_error("Deck exceeds 16 MiB.");
	}
	if (!input.eof() || input.bad())
		throw std::runtime_error("Could not read " + path);
	return data;
}
//---------------------------------------------------------------------------------------------------------------------------------//


Document Parse(const std::string& data) {
	Document doc(xmlReadMemory(data.data(), static_cast<int>(data.size()), nullptr, nullptr,
		XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING), xmlFreeDoc);
	if (!doc || doc->extSubset || (doc->intSubset && doc->intSubset->children))
		throw std::runtime_error("Expected a DKF XML deck without entity or DTD declarations.");
	auto root = xmlDocGetRootElement(doc.get());
	if (!root || !xmlStrEqual(root->name, BAD_CAST "deck"))
		throw std::runtime_error("Expected a <deck> element in the DKF file.");
	return doc;
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::string TakeText(xmlChar* value) {
	std::unique_ptr<xmlChar, decltype(xmlFree)> text(value, xmlFree);
	return text ? reinterpret_cast<const char*>(text.get()) : "";
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool IsElement(xmlNode* node, const char* name) {
	return node->type == XML_ELEMENT_NODE && xmlStrEqual(node->name, BAD_CAST name);
}
//---------------------------------------------------------------------------------------------------------------------------------//


xmlNode* FindChild(xmlNode* parent, const char* name) {
	for (auto node = parent->children; node; node = node->next) {
		if (IsElement(node, name))
			return node;
	}
	return nullptr;
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::string ChildText(xmlNode* parent, const char* name) {
	auto child = FindChild(parent, name);
	return child ? TakeText(xmlNodeGetContent(child)) : "";
}
//---------------------------------------------------------------------------------------------------------------------------------//


void SetText(xmlNode* parent, const char* name, const std::string& value) {
	auto child = FindChild(parent, name);
	if (child && TakeText(xmlNodeGetContent(child)) == value)
		return;
	if (!child && value.empty())
		return;
	if (!child)
		child = xmlNewChild(parent, nullptr, BAD_CAST name, nullptr);
	if (!child)
		throw std::bad_alloc();

	// Attach literal text so XML escaping happens during serialisation.
	xmlNodeSetContent(child, nullptr);
	auto text = xmlNewText(BAD_CAST value.c_str());
	if (!text || !xmlAddChild(child, text)) {
		xmlFreeNode(text);
		throw std::bad_alloc();
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::string Encode(const std::string& source, const std::string& name,
	const std::vector<Card>& cards) {
	auto doc = Parse(source.empty() ? "<deck/>" : source);
	auto root = xmlDocGetRootElement(doc.get());
	SetText(root, "name", name);
	auto next = root->children;
	for (const auto& card : cards) {
		while (next && !IsElement(next, "card"))
			next = next->next;
		auto node = next;
		if (next) {
			next = next->next;
		} else {
			node = xmlNewChild(root, nullptr, BAD_CAST "card", nullptr);
			if (!node)
				throw std::bad_alloc();
			if (!card.id.empty() && !xmlNewProp(node, BAD_CAST "id", BAD_CAST card.id.c_str()))
				throw std::bad_alloc();
		}
		// Keep the original DKF convention, where pile 5 is the least familiar.
		if (!xmlSetProp(node, BAD_CAST "pile", BAD_CAST std::to_string(kBoxCount + 1 - card.box).c_str()))
			throw std::bad_alloc();
		SetText(node, "front", card.front);
		SetText(node, "back", card.back);
		SetText(node, "back_example", card.example);
		SetText(node, "front_image", card.frontImage);
		SetText(node, "back_image", card.backImage);
	}
	xmlChar* output = nullptr;
	int size = 0;
	xmlDocDumpFormatMemoryEnc(doc.get(), &output, &size, "UTF-8", 1);
	std::unique_ptr<xmlChar, decltype(xmlFree)> bytes(output, xmlFree);
	if (!bytes || size <= 0)
		throw std::runtime_error("Could not encode the deck as XML.");
	if (static_cast<std::size_t>(size) > kMaxDeckSize)
		throw std::runtime_error("Deck exceeds 16 MiB.");
	std::string data(reinterpret_cast<const char*>(bytes.get()), size);
	Parse(data);
	return data;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void ReplaceFile(const std::string& path, const std::string& data, mode_t mode) {
	std::string temporary = path + ".tmp.XXXXXX";
	File file(mkstemp(temporary.data()));
	if (file.Get() < 0)
		FileError(path);

	try {
		if (fchmod(file.Get(), mode) != 0)
			FileError(temporary);
		std::size_t offset = 0;
		while (offset < data.size()) {
			ssize_t count = write(file.Get(), data.data() + offset, data.size() - offset);
			if (count < 0 && errno == EINTR)
				continue;
			if (count <= 0)
				FileError(temporary);
			offset += static_cast<std::size_t>(count);
		}
		if (fsync(file.Get()) != 0 || rename(temporary.c_str(), path.c_str()) != 0)
			FileError(path);
	} catch (...) {
		unlink(temporary.c_str());
		throw;
	}
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::string_view Trim(std::string_view text) {
	constexpr auto whitespace = " \r\n\t";
	const auto first = text.find_first_not_of(whitespace);
	if (first == std::string_view::npos)
		return {};
	return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
}
//---------------------------------------------------------------------------------------------------------------------------------//


char FoldASCII(char letter) {
	return letter >= 'A' && letter <= 'Z' ? letter + ('a' - 'A') : letter;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void ValidateCard(const Card& card) {
	if ((Trim(card.front).empty() && Trim(card.frontImage).empty())
		|| (Trim(card.back).empty() && Trim(card.backImage).empty()))
		throw std::runtime_error("Each side needs text or an image.");
}
//---------------------------------------------------------------------------------------------------------------------------------//


}

Deck::Deck(std::string path) : fPath(std::move(path)) {
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Load() {
	std::unique_ptr<char, decltype(&free)> canonical(realpath(fPath.c_str(), nullptr), free);
	if (!canonical)
		FileError(fPath);
	auto source = ReadDeck(canonical.get());
	auto doc = Parse(source);
	auto root = xmlDocGetRootElement(doc.get());
	auto name = ChildText(root, "name");
	std::vector<Card> cards;
	for (auto node = root->children; node; node = node->next) {
		if (!IsElement(node, "card"))
			continue;
		Card card;
		card.id = TakeText(xmlGetProp(node, BAD_CAST "id"));
		card.front = ChildText(node, "front");
		card.back = ChildText(node, "back");
		card.example = ChildText(node, "back_example");
		card.frontImage = ChildText(node, "front_image");
		card.backImage = ChildText(node, "back_image");
		if (xmlHasProp(node, BAD_CAST "pile")) {
			auto pileText = TakeText(xmlGetProp(node, BAD_CAST "pile"));
			int pile = 0;
			const auto result = std::from_chars(pileText.data(), pileText.data() + pileText.size(), pile);
			if (result.ec != std::errc() || result.ptr != pileText.data() + pileText.size())
				throw std::runtime_error("Invalid card pile in " + fPath);
			card.box = kBoxCount + 1 - std::clamp(pile, 1, kBoxCount);
		}
		ValidateCard(card);
		cards.push_back(std::move(card));
	}
	fPath = canonical.get();
	const auto lastSlash = fPath.find_last_of('/');
	fName = name.empty() ? fPath.substr(lastSlash + 1) : std::move(name);
	fCards = std::move(cards);
	fSource = std::move(source);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Create(const std::string& name) {
	if (Trim(name).empty())
		throw std::runtime_error("Enter a deck name.");
	Save(name, {}, true);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Rename(const std::string& name) {
	if (Trim(name).empty())
		throw std::runtime_error("Enter a deck name.");
	Save(name, fCards);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Add(Card card) {
	ValidateCard(card);
	auto cards = fCards;
	std::size_t nextID = cards.size();
	do {
		card.id = "_" + std::to_string(nextID++);
	} while (std::any_of(cards.begin(), cards.end(), [&](const Card& existing) {
		return existing.id == card.id;
	}));
	card.box = 1;
	cards.push_back(std::move(card));
	Save(fName, cards);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Edit(std::size_t index, Card card) {
	ValidateCard(card);
	auto cards = fCards;
	card.id = cards.at(index).id;
	card.box = cards[index].box;
	cards[index] = std::move(card);
	Save(fName, cards);
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Grade(std::size_t index, bool correct) {
	auto cards = fCards;
	auto& card = cards.at(index);
	card.box = correct ? std::min(card.box + 1, kBoxCount) : 1;
	Save(fName, cards);
}
//---------------------------------------------------------------------------------------------------------------------------------//


bool Deck::Answer(std::size_t index, const std::string& answer, bool reversed) {
	const auto& card = fCards.at(index);
	const auto expected = Trim(reversed ? card.front : card.back);
	if (expected.empty())
		throw std::runtime_error("Reveal the image and grade this card yourself.");
	const auto response = Trim(answer);
	const bool correct = std::equal(response.begin(), response.end(), expected.begin(), expected.end(),
		[](char first, char second) { return FoldASCII(first) == FoldASCII(second); });
	Grade(index, correct);
	return correct;
}
//---------------------------------------------------------------------------------------------------------------------------------//


const std::string& Deck::Path() const {
	return fPath;
}
//---------------------------------------------------------------------------------------------------------------------------------//


const std::string& Deck::Name() const {
	return fName;
}
//---------------------------------------------------------------------------------------------------------------------------------//


const std::vector<Card>& Deck::Cards() const {
	return fCards;
}
//---------------------------------------------------------------------------------------------------------------------------------//


std::vector<std::size_t> Deck::Box(int box) const {
	std::vector<std::size_t> indices;
	for (std::size_t index = 0; index < fCards.size(); ++index) {
		if (fCards[index].box == box)
			indices.push_back(index);
	}
	return indices;
}
//---------------------------------------------------------------------------------------------------------------------------------//


void Deck::Save(const std::string& name, const std::vector<Card>& cards, bool creating) {
	auto data = Encode(creating ? std::string() : fSource, name, cards);
	auto savedName = name;
	auto savedCards = cards;

	// Keep the lock on a stable inode while the destination is replaced.
	const auto lockPath = fPath + ".lock";
	File lock(open(lockPath.c_str(), O_CREAT | O_RDWR, 0600));
	if (lock.Get() < 0)
		FileError(lockPath);
	struct flock request {};
	request.l_type = F_WRLCK;
	request.l_whence = SEEK_SET;
	while (fcntl(lock.Get(), F_SETLKW, &request) < 0) {
		if (errno != EINTR)
			FileError(lockPath);
	}

	struct stat entry {};
	if (creating) {
		if (lstat(fPath.c_str(), &entry) == 0)
			throw std::runtime_error("A file already exists at " + fPath);
		if (errno != ENOENT)
			FileError(fPath);
	} else {
		if (lstat(fPath.c_str(), &entry) != 0)
			FileError(fPath);
		if (!S_ISREG(entry.st_mode) || ReadDeck(fPath) != fSource)
			throw std::runtime_error("The deck changed on disk. Reopen it and try again.");
	}

	ReplaceFile(fPath, data, creating ? 0600 : entry.st_mode & 0777);
	fName = std::move(savedName);
	fCards = std::move(savedCards);
	fSource = std::move(data);
}
//---------------------------------------------------------------------------------------------------------------------------------//


int ParseBox(const std::string& text) {
	int box = 0;
	const auto result = std::from_chars(text.data(), text.data() + text.size(), box);
	if (result.ec != std::errc() || result.ptr != text.data() + text.size() || box < 1
		|| box > kBoxCount)
		throw std::runtime_error("Choose a box from 1 to 5.");
	return box;
}
//---------------------------------------------------------------------------------------------------------------------------------//


}

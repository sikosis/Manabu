// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace manabu {

inline constexpr int kPileCount = 5;
inline constexpr std::size_t kEndOfPile = static_cast<std::size_t>(-1);

struct Card {
	std::string id;
	std::string front;
	std::string back;
	std::string example;
	int pile = kPileCount;
	std::string frontImage{};
	std::string backImage{};
};

class Deck {
public:
	explicit Deck(std::string path);
	void Load();
	void Create(const std::string& name);
	void Rename(const std::string& name);
	void Add(Card card);
	void Edit(std::size_t index, Card card);
	void Grade(std::size_t index, bool correct);
	bool Answer(std::size_t index, const std::string& answer, bool reversed);

	const std::string& Path() const;
	const std::string& Name() const;
	const std::vector<Card>& Cards() const;
	std::vector<std::size_t> Pile(int pile) const;

private:
	void Save(const std::string& name, const std::vector<Card>& cards, bool creating = false);

	std::string fPath;
	std::string fName;
	std::vector<Card> fCards;
	std::string fSource;
};

int ParsePile(const std::string& text);

}

#!/bin/sh
set -eu

cli=${1:?pass the path to manabu-cli}
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
deck="$temp/Study deck.dkf"

expect_failure() {
	if "$@" >"$temp/error" 2>&1; then
		printf 'Unexpected success: %s\n' "$*" >&2
		exit 1
	fi
}

"$cli" --version | grep -Fx "v$(cat VERSION)"
"$cli" new "$deck" 'First deck'
cp "$deck" "$temp/original"
expect_failure "$cli" new "$deck" 'Replacement'
expect_failure "$cli" add "$deck" '  ' 'empty question'
expect_failure "$cli" add "$deck" "$(printf 'bad\001text')" 'bad XML'
cmp "$deck" "$temp/original"

"$cli" add "$deck" '水 & 火' 'Water < Fire' 'An example'
"$cli" add "$deck" '猫' 'Cat'
printf '  WATER < fire  \n/quit\n' | "$cli" study "$deck" | grep -F 'Correct. Box 2.'
"$cli" list "$deck" >"$temp/list"
grep -F '[box 2] 水 & 火 → Water < Fire' "$temp/list"
grep -F '[box 1] 猫 → Cat' "$temp/list"
printf 'wrong\n' | "$cli" study "$deck" 2 --reverse | grep -F 'Incorrect. Answer: 水 & 火. Box 1.'
printf '水 & 火\n' | "$cli" study "$deck" 1 --reverse | grep -F 'Example: An example'

"$cli" rename "$deck" 'Updated & reviewed'
"$cli" edit "$deck" 1 '川' 'River'
"$cli" list "$deck" >"$temp/list"
grep -Fx 'Updated & reviewed' "$temp/list"
grep -F '[box 2] 川 → River' "$temp/list"
grep -q 'An example' "$deck"
for box in 2 3 4; do
	printf 'river\n' | "$cli" study "$deck" "$box" | grep -F "Correct. Box $((box + 1))."
done
cp "$deck" "$temp/before"
expect_failure "$cli" study "$deck" 0
expect_failure "$cli" study "$deck" 6
expect_failure "$cli" edit "$deck" 0 'x' 'y'
"$cli" study "$deck" 5 </dev/null
cmp "$deck" "$temp/before"

legacy="$temp/legacy.dkf"
{
	printf '<?xml version="1.0" encoding="ISO-8859-1"?>\n'
	printf '<!DOCTYPE deck SYSTEM "/etc/xml/granule/granule.dtd">\n'
	printf '<deck><name>Caf\351</name><author>Original Author</author>\n'
	printf '<card id="_5"><front>caf\351</front><back>coffee</back><back_example>Un caf\351.</back_example><front_sound>test.ogg</front_sound></card>\n'
	printf '<card id="_6" pile="1"><front>un</front><back>one</back></card>\n'
	printf '<card id="_7" pile="9"><front>deux</front><back>two</back></card></deck>\n'
} >"$legacy"
"$cli" list "$legacy" | grep -F '[box 1] café → coffee'
"$cli" list "$legacy" | grep -F '[box 5] un → one'
printf 'one\n' | "$cli" study "$legacy" 5 | grep -F 'Correct. Box 5.'
printf 'wrong\n' | "$cli" study "$legacy" 5 | grep -F 'Incorrect. Answer: one. Box 1.'
printf 'coffee\n/quit\n' | "$cli" study "$legacy" 1 | grep -F 'Un café.'
grep -F 'id="_6" pile="5"' "$legacy"
grep -F 'id="_5" pile="4"' "$legacy"
grep -F 'id="_7" pile="5"' "$legacy"
grep -F '<author>Original Author</author>' "$legacy"
grep -F '<front_sound>test.ogg</front_sound>' "$legacy"

printf '<deck><name>Broken' >"$temp/invalid.dkf"
expect_failure "$cli" list "$temp/invalid.dkf"
printf '<!DOCTYPE deck [<!ENTITY secret SYSTEM "file:///etc/passwd">]><deck><name>&secret;</name></deck>' >"$temp/entity.dkf"
expect_failure "$cli" list "$temp/entity.dkf"
expect_failure "$cli" list "$temp/missing.dkf"

# Each command reopens the deck from disk, including after editing and grading.
visual="$temp/Images.dkf"
"$cli" new "$visual" 'Image review'
"$cli" add "$visual" 'Prompt text' 'Answer text'
"$cli" image "$visual" 1 front 'images/a & b.png'
"$cli" image "$visual" 1 back 'images/answer.png'
"$cli" edit "$visual" 1 '' ''
"$cli" list "$visual" | grep -F '[box 1]  →  [front image: images/a & b.png] [back image: images/answer.png]'
printf 'maybe\ny\n' | "$cli" study "$visual" | grep -F 'Correct. Box 2.'
printf 'n\n' | "$cli" study "$visual" 2 --reverse | grep -F 'Incorrect. Box 1.'
"$cli" list "$visual" | grep -F '[box 1]'
cp "$visual" "$temp/before"
expect_failure "$cli" image "$visual" 1 back ''
cmp "$temp/before" "$visual"
"$cli" edit "$visual" 1 'Prompt text' 'Answer text'
"$cli" image "$visual" 1 back ''
"$cli" list "$visual" | grep -Fx '1 [box 1] Prompt text → Answer text [front image: images/a & b.png]'

printf 'CLI integration checks passed.\n'

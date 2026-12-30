#include <d2rl_ui/text_model.hpp>

#include <cstdio>

using d2rl_ui::TextModel;

namespace {

int Failed = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			std::printf("line %d: %s\n", __LINE__, #condition); \
			++Failed; \
		} \
	} while (false)

// Every character is one wide, so the width of a line is its length.
auto Model(float width, size_t max = 1000) -> TextModel {
	return { [](char32_t) { return 1.0F; }, width, max };
}

}

int main() {
	// Wrapping: after the last space, spaces can hang, and a long word breaks.
	auto text = Model(10);
	text.Set("alpha beta gamma");
	CHECK(text.Lines() == 2 && text.LineText(0) == "alpha beta " && text.LineText(1) == "gamma");
	text.Set("abcdefghijklmnop");
	CHECK(text.Lines() == 2 && text.LineText(0) == "abcdefghij" && text.LineText(1) == "klmnop");
	text.Set("one\n\ntwo\n");
	CHECK(text.Lines() == 4 && text.LineText(1).empty() && text.LineText(3).empty());
	text.Set("a\r\nb\rc\td");
	CHECK(text.Text() == "a\nb\nc d");

	// Up and down keep the place, also over a shorter line.
	text.Set("abcdefgh\nab\nabcdefgh");
	text.Place(6, false);
	text.Down(false);
	CHECK(text.CursorLine() == 1 && text.Cursor() == 11);
	text.Down(false);
	CHECK(text.CursorLine() == 2 && text.Cursor() == 18);
	text.Up(false);
	text.Up(false);
	CHECK(text.Cursor() == 6);
	text.Up(false);
	CHECK(text.Cursor() == 0);

	// Selection: moving with shift, replacing, and collapsing.
	text.Set("hello world");
	text.Right(true);
	text.Right(true);
	CHECK(text.Selected() && text.SelectedText() == "he");
	text.Right(false);
	CHECK(!text.Selected() && text.Cursor() == 2);
	text.SelectAll();
	text.Type(U'x');
	CHECK(text.Text() == "x" && text.Cursor() == 1);
	text.Set("hello world");
	text.Place(8, false);
	text.SelectWord();
	CHECK(text.SelectedText() == "world");
	text.Backspace();
	CHECK(text.Text() == "hello ");
	text.Backspace(true);
	CHECK(text.Text().empty());
	text.Backspace();
	text.Delete();
	CHECK(text.Text().empty() && text.Lines() == 1);

	// Words, and the ends of lines and of the text.
	text.Set("one, two three");
	text.Right(false, true);
	CHECK(text.Cursor() == 5);
	text.End(false, true);
	text.Left(false, true);
	CHECK(text.Cursor() == 9);
	text.Home(false);
	CHECK(text.Cursor() == text.LineAt(text.CursorLine()).begin);

	// The limit counts characters, and a paste is cut to the room.
	auto small = Model(10, 5);
	small.Paste("abc");
	small.Paste("defg");
	CHECK(small.Text() == "abcde");
	small.SelectAll();
	small.Paste("Übergroße");
	CHECK(small.Text() == "Überg");

	// A click takes the nearest place between two characters.
	text.Set("abcd");
	CHECK(text.At(0, 1.4F) == 1 && text.At(0, 1.6F) == 2 && text.At(0, 99) == 4 && text.At(5, -1) == 0);

	if (Failed == 0) std::printf("text model: ok\n");
	return Failed == 0 ? 0 : 1;
}

// The spacing and size tokens of the setting rows (design/setting-rows/2-layout.md). Panel units.
#pragma once

namespace d2rl_ui::theme {

inline constexpr int ColumnGap   = 24;
inline constexpr int Indent      = 16;
inline constexpr int SectionGap  = 24;
inline constexpr int Row         = 100; // Options
inline constexpr int RowDense    = 90;  // Create Game
inline constexpr int SectionHead = 100;
inline constexpr int HeadingCaps = 36;  // height of the letters of a section title, which is centered in its head
inline constexpr int DividerY    = 78;  // top of the divider under a title of one line: close to the text, so the room is below the line
inline constexpr int Divider     = 16;  // height of PauseMenu\Divider
inline constexpr int LabelMin    = 300;
inline constexpr int FieldOffset = 54;  // Create Game: the field below its label
inline constexpr int LeadingText = 100; // Create Game: the text next to a checkbox
inline constexpr int StackedPad  = 12;  // below a stacked control
inline constexpr int CardPadding = 40;  // the left end of the list art has an ornament
inline constexpr int CardHeight  = 126; // of the list art
inline constexpr int ValueWidth  = 200; // of a read only value
inline constexpr int SliderValue = 150; // the value left of a slider

// Of $MediumFontSize, estimated on the screen. Text cannot be measured while a layout is built.
inline constexpr int CharWidth  = 19;
inline constexpr int WideCharWidth = 34; // Chinese, Japanese, Korean
inline constexpr int TitleCharWidth     = 34; // of a section title
inline constexpr int TitleWideCharWidth = 54;
inline constexpr int TitleLineHeight    = 56;
inline constexpr int LineHeight = 38;
inline constexpr int LabelPad   = 12; // above and below a label of several lines

inline constexpr float SliderScale    = 0.7F;
inline constexpr float SliderMinScale = 0.6F;
inline constexpr float ButtonScale    = 0.7F;

// Of a Table (design/table), from the header of the Key bindings and the rows of the Ladder.
inline constexpr int TableHeader      = 58; // the two sort arrows
inline constexpr int TableHeaderGap   = 12;
inline constexpr int TableCellPadding = 10; // at the two ends of a row
inline constexpr int TableArrowGap    = 12;  // between a title and its arrows
inline constexpr int TableRow         = 54;
inline constexpr int   TableTitlePoints = 32;    // $MediumLargeFontSize
inline constexpr float TableArrowScale  = 1.2F;  // of the arrows next to a title of TableTitlePoints

// An em of the fonts of the game, in panel units for each point of the size. Measured on the screen.
inline constexpr float UnitsPerPoint = 1.28F;

// Black over a disabled slider, dropdown or checkbox: the game does not gray all of them (layout.hpp, Shade).
inline constexpr float DisabledShade = 0.55F;

}

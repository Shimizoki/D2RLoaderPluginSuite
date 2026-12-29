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

// Black over a disabled slider or dropdown: the SDK cannot gray their text or handle.
inline constexpr float DisabledShade = 0.55F;

}

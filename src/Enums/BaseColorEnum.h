#ifndef BASE_COLOR_ENUM_H
#define BASE_COLOR_ENUM_H
#include <string>
#include <vector>
#include <cstdint>
#include <M5Cardputer.h>

enum class BaseColorEnum {
    Black,
    Navy,
    DarkGreen,
    DarkCyan,
    Maroon,
    Purple,
    Olive,
    LightGrey,
    LightGray,
    DarkGrey,
    DarkGray,
    Blue,
    Green,
    Cyan,
    Red,
    Magenta,
    Yellow,
    White,
    Orange,
    GreenYellow,
    Pink,
    Brown,
    Gold,
    Silver,
    SkyBlue,
    Violet,
    Transparent
};

class BaseColorEnumMapper {
public:
    static std::string toString(BaseColorEnum color) {
        switch (color) {
            case BaseColorEnum::Black: return "Black";
            case BaseColorEnum::Navy: return "Navy";
            case BaseColorEnum::DarkGreen: return "Dark Green";
            case BaseColorEnum::DarkCyan: return "Dark Cyan";
            case BaseColorEnum::Maroon: return "Maroon";
            case BaseColorEnum::Purple: return "Purple";
            case BaseColorEnum::Olive: return "Olive";
            case BaseColorEnum::LightGrey: return "Light Grey";
            case BaseColorEnum::LightGray: return "Light Gray";
            case BaseColorEnum::DarkGrey: return "Dark Grey";
            case BaseColorEnum::DarkGray: return "Dark Gray";
            case BaseColorEnum::Blue: return "Blue";
            case BaseColorEnum::Green: return "Green";
            case BaseColorEnum::Cyan: return "Cyan";
            case BaseColorEnum::Red: return "Red";
            case BaseColorEnum::Magenta: return "Magenta";
            case BaseColorEnum::Yellow: return "Yellow";
            case BaseColorEnum::White: return "White";
            case BaseColorEnum::Orange: return "Orange";
            case BaseColorEnum::GreenYellow: return "Green Yellow";
            case BaseColorEnum::Pink: return "Pink";
            case BaseColorEnum::Brown: return "Brown";
            case BaseColorEnum::Gold: return "Gold";
            case BaseColorEnum::Silver: return "Silver";
            case BaseColorEnum::SkyBlue: return "Sky Blue";
            case BaseColorEnum::Violet: return "Violet";
            case BaseColorEnum::Transparent: return "Transparent";
        }
        return "Unknown Color";
    }

    static uint32_t toColorValue(BaseColorEnum color) {
        switch (color) {
            case BaseColorEnum::Black:        return TFT_BLACK;
            case BaseColorEnum::Navy:         return TFT_NAVY;
            case BaseColorEnum::DarkGreen:    return TFT_DARKGREEN;
            case BaseColorEnum::DarkCyan:     return TFT_DARKCYAN;
            case BaseColorEnum::Maroon:       return TFT_MAROON;
            case BaseColorEnum::Purple:       return TFT_PURPLE;
            case BaseColorEnum::Olive:        return TFT_OLIVE;
            case BaseColorEnum::LightGrey:    return TFT_LIGHTGREY;
            case BaseColorEnum::LightGray:    return TFT_LIGHTGRAY;
            case BaseColorEnum::DarkGrey:     return TFT_DARKGREY;
            case BaseColorEnum::DarkGray:     return TFT_DARKGRAY;
            case BaseColorEnum::Blue:         return TFT_BLUE;
            case BaseColorEnum::Green:        return TFT_GREEN;
            case BaseColorEnum::Cyan:         return TFT_CYAN;
            case BaseColorEnum::Red:          return TFT_RED;
            case BaseColorEnum::Magenta:      return TFT_MAGENTA;
            case BaseColorEnum::Yellow:       return TFT_YELLOW;
            case BaseColorEnum::White:        return TFT_WHITE;
            case BaseColorEnum::Orange:       return TFT_ORANGE;
            case BaseColorEnum::GreenYellow:  return TFT_GREENYELLOW;
            case BaseColorEnum::Pink:         return TFT_PINK;
            case BaseColorEnum::Brown:        return TFT_BROWN;
            case BaseColorEnum::Gold:         return TFT_GOLD;
            case BaseColorEnum::Silver:       return TFT_SILVER;
            case BaseColorEnum::SkyBlue:      return TFT_SKYBLUE;
            case BaseColorEnum::Violet:       return TFT_VIOLET;
            case BaseColorEnum::Transparent:  return TFT_TRANSPARENT;
            default:                          return TFT_BLACK; // Fallback
        }
    }

    static std::vector<std::string> getAllColorNames() {
        static const std::vector<BaseColorEnum> allColors = {
            BaseColorEnum::Black, BaseColorEnum::Navy, BaseColorEnum::DarkGreen,
            BaseColorEnum::DarkCyan, BaseColorEnum::Maroon, BaseColorEnum::Purple,
            BaseColorEnum::Olive, BaseColorEnum::LightGrey, BaseColorEnum::LightGray,
            BaseColorEnum::DarkGrey, BaseColorEnum::DarkGray, BaseColorEnum::Blue,
            BaseColorEnum::Green, BaseColorEnum::Cyan, BaseColorEnum::Red,
            BaseColorEnum::Magenta, BaseColorEnum::Yellow, BaseColorEnum::White,
            BaseColorEnum::Orange, BaseColorEnum::GreenYellow, BaseColorEnum::Pink,
            BaseColorEnum::Brown, BaseColorEnum::Gold, BaseColorEnum::Silver,
            BaseColorEnum::SkyBlue, BaseColorEnum::Violet, BaseColorEnum::Transparent
        };

        std::vector<std::string> colorNames;
        for (const auto& color : allColors) {
            colorNames.push_back(toString(color));
        }
        return colorNames;
    }
};

#endif // BASE_COLOR_ENUM_H

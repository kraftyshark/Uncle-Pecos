// Uncle Pecos - parameter table (shared by DSP, processor and GUI)
#pragma once

namespace unclepecos
{

enum class Kind { Toggle, Choice, Percent, Db, Bipolar };

struct ParamSpec
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    const char* choices;
};

enum P
{
    Body, Pickup, BodyAmt, MicPos, Strings, Piezo,
    Bass, Mid, Treble, Comp, Room, Width,
    Mix, OutGain, Power,
    NumParams
};

inline const ParamSpec& spec (int p)
{
    using K = Kind;
    static const ParamSpec s[NumParams] = {
        { "body",    "Body",          K::Choice,   0, 4, 0, "Dreadnought|Grand Auditorium|Jumbo|Orchestra (OM)|Parlor" },
        { "pickup",  "Your Pickup",   K::Choice,   0, 3, 0, "Single Coil|Humbucker|P-90|Active / Clean" },
        { "bodyamt", "Body",          K::Percent,  0, 1, 0.75f, nullptr },
        { "micpos",  "Mic Position",  K::Percent,  0, 1, 0.45f, nullptr },
        { "strings", "Strings",       K::Percent,  0, 1, 0.5f, nullptr },
        { "piezo",   "Piezo Blend",   K::Percent,  0, 1, 0.0f, nullptr },
        { "bass",    "Bass",          K::Db,     -12, 12, 0, nullptr },
        { "mid",     "Mid",           K::Db,     -12, 12, 0, nullptr },
        { "treble",  "Treble",        K::Db,     -12, 12, 0, nullptr },
        { "comp",    "Comp",          K::Percent,  0, 1, 0.3f, nullptr },
        { "room",    "Room",          K::Percent,  0, 1, 0.15f, nullptr },
        { "width",   "Width",         K::Percent,  0, 1, 0.5f, nullptr },
        { "mix",     "Mix",           K::Percent,  0, 1, 1.0f, nullptr },
        { "out",     "Output",        K::Db,     -24, 24, 0, nullptr },
        { "power",   "Power",         K::Toggle,   0, 1, 1, nullptr },
    };
    return s[(p >= 0 && p < NumParams) ? p : 0];
}

inline const char* bodyBlurb (int b)
{
    static const char* t[5] = {
        "Big, booming dreadnought: deep bass, scooped mids (Martin D-style)",
        "Balanced grand auditorium: tight, bright, articulate (Taylor GA-style)",
        "Jumbo: huge low end and bloom for big strummers",
        "Orchestra Model: even, focused and sweet for fingerstyle",
        "Parlor: small, dry, woody and mid-forward. Old blues!",
    };
    return t[(b >= 0 && b < 5) ? b : 0];
}

} // namespace unclepecos

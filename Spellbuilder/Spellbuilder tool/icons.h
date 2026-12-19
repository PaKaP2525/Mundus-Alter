#pragma once
// Class icons embedded in the program (see icons_data.cpp). No raylib in here.

struct IconData {
    const char* name;            // class name, e.g. "Bard"
    const unsigned char* data;   // PNG file, white with transparency
    int size;                    // size of data in bytes
};

extern const IconData CLASS_ICONS[];
extern const int NUM_CLASS_ICONS;

// The icon of a class (exact name, e.g. "Bard"), or nullptr if there is none.
const IconData* iconForClass(const char* className);

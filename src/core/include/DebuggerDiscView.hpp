#ifndef DEBUGGERDISCVIEW_HPP
#define DEBUGGERDISCVIEW_HPP

struct DebuggerDiscViewState {
    int drive = 0;
    int side = 0;
    int track = 0;
    int first_line = 0;
    int line_count = 1;
};

#endif // DEBUGGERDISCVIEW_HPP

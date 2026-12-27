// SPDX-License-Identifier: AGPL-3.0-or-later
void SetCutsceneEvents(u8* ptr) {
#ifdef PLATFORM_PSYZ
    u8* resolved = CS_PTR(ptr);
    // Skipping steps one byte too many after each letter, so an operand can be
    // read as an opcode: in MAR, SET_FLAG(12) turns into SET_EVENTS of
    // 0x80103068. The PS1 then reads the events from DRA code, where the first
    // one is 2164 frames away and the scene ends before that. There is no such
    // address here, and the next frame would read NULL.
    if (resolved == NULL) {
        g_Dialogue.hasEvents = 0;
        return;
    }
    g_Dialogue.eventCur = resolved;
#else
    g_Dialogue.eventCur = CS_PTR(ptr);
#endif
    g_Dialogue.timer = 0;
    g_Dialogue.hasEvents = 1;
}

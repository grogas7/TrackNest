#pragma once

/** Everything the menus, shortcuts and the actions panel can do. MainComponent performs them. */
namespace commandIDs
{
    enum
    {
        newProject = 1,
        openProject,
        saveProject,
        saveProjectAs,
        findMissingAudio,
        editSettings,
        quitApp,
        importAudio,
        insertTone,
        undoEdit,
        redoEdit,
        cutClips,
        copyClips,
        pasteClips,
        duplicateClips,
        splitClips,
        deleteClips,
        addTrack,
        addReturnTrack,
        removeTrack,
        togglePlay,
        returnToStart,
        zoomIn,
        zoomOut,
        toggleActions,
        toggleBrowser,
        toggleMixer,
        togglePianoRoll,
        toggleKeyboard,
        insertMidiClip,
        toggleRecord,
        showAbout,
        toggleMetronome,
        toggleWriteAutomation,
        toggleSnap
    };
}

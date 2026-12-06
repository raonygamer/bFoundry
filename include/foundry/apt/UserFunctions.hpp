#pragma once

#include <foundry/GPointer.hpp>

// The callbacks through which Apt asks the game for what it does not do itself, as BLACK's
// (USA default.xbe) lays them out: Castaway's AptUserFunctions, without its last field,
// pfnCustomSavedInputHandler, which BLACK's Apt does not have yet. installAptFuncs
// (0x121CB0) fills them in, before AptInitialize. See docs/apt.md for what BLACK puts in each.
namespace foundry::apt
{
    struct UserFunctions
    {
        GPointer<void> MemAlloc;
        GPointer<void> MemFree;
        GPointer<void> MemFreeSize;
        GPointer<void> AssertFail;
        GPointer<void> SetBackgroundColour;
        GPointer<void> DebugPrint;
        GPointer<void> DebugAddSavedInput;
        GPointer<void> DebugSetScreenGrabPending;
        GPointer<void> LoadAnimation;
        GPointer<void> FreeAnimation;
        GPointer<void> FreeConstantTable;
        GPointer<void> LoadAnimationCompleted;
        GPointer<void> Command;
        GPointer<void> LoadVariables;
        GPointer<void> LoadVariablesNULL;
        GPointer<void> SetExternVariable;
        GPointer<void> GetExternVariable;
        GPointer<void> SendVariables;
        GPointer<void> AllocateString;
        GPointer<void> DeallocateString;
        GPointer<void> DrawString;
        GPointer<void> LoadSound;
        GPointer<void> FreeSound;
        GPointer<void> StartSound;
        GPointer<void> StartSoundStream;
        GPointer<void> LoadTexture;
        GPointer<void> FreeTexture;
        GPointer<void> BindTexture;
        GPointer<void> LoadRenderingUnit;
        GPointer<void> FreeRenderingUnit;
        GPointer<void> SetVertexMatrix;
        GPointer<void> SetColourTransform;
        GPointer<void> DrawRenderingUnit;
        GPointer<void> CustomControlRender;
        GPointer<void> CustomControlUpdate;
        GPointer<void> PointHitTest;
        GPointer<void> GetRealTimeClock;
        GPointer<void> GetBytesTotal;
        GPointer<void> GetBytesLoaded;
        GPointer<void> UninitializedVarAccess;
        GPointer<void> GetStageHeight;
        GPointer<void> GetStageWidth;
    };

    static_assert(sizeof(UserFunctions) == 0xA8);
}

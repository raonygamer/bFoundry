#pragma once

#include <foundry/GPointer.hpp>

namespace foundry::apt
{
    /// Services registered by BLACK for Apt to call.
    ///
    /// @note The callbacks through which Apt asks the game for what it does not do itself, as BLACK's (USA
    ///       default.xbe) lays them out: Castaway's AptUserFunctions, without its last field,
    ///       pfnCustomSavedInputHandler, which BLACK's Apt does not have yet. installAptFuncs (0x121CB0) fills
    ///       them in, before AptInitialize. See docs/apt.md for what BLACK puts in each.
    struct UserFunctions
    {
        GPointer<void> MemAlloc;                  ///< Allocates from the front-end heap at FE+0xE98.
        GPointer<void> MemFree;                   ///< Returns a block to the front-end heap.
        GPointer<void> MemFreeSize;               ///< Deallocation callback receiving the block size.
        GPointer<void> AssertFail;                ///< Reports a failed Apt assertion.
        GPointer<void> SetBackgroundColour;       ///< Handles a request to change the stage background.
        GPointer<void> DebugPrint;                ///< Destination for Apt diagnostics.
        GPointer<void> DebugAddSavedInput;        ///< Recording hook for debug input.
        GPointer<void> DebugSetScreenGrabPending; ///< Debug capture request.
        /// Finds the movie with FrontEnd::FindMovie and calls AptCompleteAnimationAsyncLoad.
        GPointer<void> LoadAnimation;
        GPointer<void> FreeAnimation;          ///< Notification that movie data may be released.
        GPointer<void> FreeConstantTable;      ///< Notification that a movie's script constants may be released.
        GPointer<void> LoadAnimationCompleted; ///< Notification of a completed movie load.
        GPointer<void> Command;                ///< Script command callback that returns immediately in BLACK.
        GPointer<void> LoadVariables;          ///< Request for external script variables.
        GPointer<void> LoadVariablesNULL;      ///< Alternate variable-loading slot named LoadVariablesNULL in Apt.
        GPointer<void> SetExternVariable;      ///< Writes a binding shared with the page's game code.
        GPointer<void> GetExternVariable;      ///< Reads a binding shared with the page's game code.
        GPointer<void> SendVariables;          ///< Outbound variable transfer request.
        GPointer<void> AllocateString;         ///< Requests storage for front-end text.
        GPointer<void> DeallocateString;       ///< Releases storage for front-end text.
        GPointer<void> DrawString;             ///< Draws text through the front end.
        GPointer<void> LoadSound;              ///< Remembers playback numbers for named menu sounds.
        GPointer<void> FreeSound;              ///< Release callback that leaves registered sound numbers intact.
        GPointer<void> StartSound;             ///< Plays a numbered effect through FrontEnd::PlaySound.
        GPointer<void> StartSoundStream;       ///< Callback for streaming audio from a movie.
        GPointer<void> LoadTexture;            ///< Texture resource request for a movie.
        GPointer<void> FreeTexture;            ///< Notification that a movie no longer needs its texture.
        GPointer<void> BindTexture;            ///< Selects the texture used by a mesh.
        GPointer<void> LoadRenderingUnit;      ///< Resolves a shape's geometry by its resource key.
        GPointer<void> FreeRenderingUnit;      ///< Notification that shape geometry can be released.
        GPointer<void> SetVertexMatrix;        ///< Installs the transform for subsequent geometry.
        GPointer<void> SetColourTransform;     ///< Installs colour multipliers and offsets for drawing.
        GPointer<void> DrawRenderingUnit;      ///< Queues a shape in the game's 2D batch.
        GPointer<void> CustomControlRender;    ///< Drawing hook for a custom control.
        GPointer<void> CustomControlUpdate;    ///< Update hook for a custom control.
        GPointer<void> PointHitTest;           ///< Request to test a point against a shape.
        GPointer<void> GetRealTimeClock;       ///< Time source requested by Apt.
        GPointer<void> GetBytesTotal;          ///< Query for the total size of a load.
        GPointer<void> GetBytesLoaded;         ///< Query for progress through a load.
        GPointer<void> UninitializedVarAccess; ///< Diagnostic hook for a missing script value.
        GPointer<void> GetStageHeight;         ///< Stage height reported from 0x295CBC.
        GPointer<void> GetStageWidth;          ///< Stage width reported from the same word as the height at 0x295CBC.
    };

    static_assert(sizeof(UserFunctions) == 0xA8);
}

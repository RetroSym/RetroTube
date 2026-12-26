// gpu_if: the line between the app (CUiView, CUiPage) and its screens drawn by the graphics chip
// (gpu/, OpenGL ES 2.0). A phone without that chip keeps the screens drawn by the processor (ui_view).
#ifndef GPU_IF_H
#define GPU_IF_H
#include "ui_model.h"

class CCoeControl;
struct TPointerEvent;
class CFbsBitmap;
class CImageDecoder;
class RFs;

enum TGpuDo
    {
    EGpuSearch = 0,
    EGpuBack,            // the arrow on a page
    EGpuAppMenu,
    EGpuWatchBtn,        // arg: TUiWatchBtn
    EGpuWatchOpen        // arg: index in up next
    };

// ---- a page of the app (CUiPage) as rows
enum TGpuRowKind
    {
    EGrTitle = 0, EGrStrap, EGrText, EGrError, EGrItem, EGrCards, EGrChips, EGrSet, EGrLib, EGrMoods,
    EGrRecent, EGrMore, EGrSkel,
    EGrFlow,             // iList as a cover flow, swiped sideways
    EGrFaces             // the channel pictures of the videos in iList
    };
class TGpuRow
    {
public:
    TInt iKind;
    const CUiItem* iItem;
    const CUiItem* iItem2;                    // moods: the right one
    const RPointerArray<CUiItem>* iList;      // cards
    TPtrC iText, iText2;                      // settings: iText2 is the value
    TInt iIcon;
    TBool iMore;                              // titles: "See all"; EGrMore: loading now
    TInt iSel;                                // -1 no select mode, 0 / 1
    };
enum TGpuPageFlags
    {
    EGfHead = 1,         // a big cover on top, like a playlist
    EGfSort = 2,         // a tap on the line under the title changes the order
    EGfShuffle = 16,
    EGfSelect = 32,      // choosing videos
    EGfNoDl = 64,        // nothing to download here
    EGfQuery = 128,      // the line is the search text
    EGfRound = 512,      // a channel's picture
    EGfLetters = 1024    // sorted by name: letters beside the fast scroll bar
    };
class TGpuHead
    {
public:
    TPtrC iTitle, iArtist, iLine;
    TPtrC8 iCover;
    TInt iFlags;
    };
enum TGpuPageAct { EGaRow = 0 /* aSub: card, chip or tile */, EGaMenu, EGaSort, EGaShuffle, EGaPlay, EGaQuery, EGaSelAll, EGaBulk /* aRow: TUiBulk */ };

class MGpuPage
    {
public:
    virtual TInt GpuGen() = 0;                       // changes when the rows were built again
    virtual TInt GpuRows() = 0;
    virtual void GpuRow(TInt aRow, TGpuRow& aOut) = 0;
    virtual void GpuHead(TGpuHead& aOut) = 0;
    virtual TInt GpuChips(TInt& aOn) = 0;            // how many, and the chosen one or -1
    virtual const TDesC& GpuChip(TInt aI) = 0;
    virtual void GpuAct(TInt aAct, TInt aRow, TInt aSub) = 0;   // may delete the page
    };

// what plays: a video, or a video's sound alone in the audio player
class TGpuWatch
    {
public:
    const CUiItem* iItem;           // NULL: nothing
    const CUiWatchInfo* iInfo;      // NULL: not known (sound only)
    TBool iVideo;                   // there is a moving picture to place
    TInt iState;                    // TUiPlayState
    TInt iPosMs, iLenMs, iAvailMs;
    TInt iQuality;                  // 360: 360p; 0: not known
    TPtrC iMsg;                     // why it does not play yet, or at all
    };

class MGpuHost
    {
public:
    virtual MUiModel& GpuModel() = 0;
    virtual void GpuWatch(TGpuWatch& aOut) = 0;
    // where the video's window goes, in screen pixels; empty: hidden. aTurn 1 / 2: turned like CGl2d
    virtual void GpuPlaceVideo(const TRect& aRect, TInt aTurn) = 0;
    virtual void GpuCloseWatch() = 0;                // stop and forget what plays
    // a cover's file for a picture address. KErrNone: aFile; KErrNotReady: being fetched,
    // CoverReady follows; else there is none
    virtual TInt GpuCoverSrc(const TDesC8& aId, TDes& aFile) = 0;
    // this one runs on the cover thread
    virtual CImageDecoder* GpuDecoderL(RFs& aFs, const TDesC& aFile) = 0;
    // an icon's coverage, aSize x aSize bytes
    virtual void GpuIcon(TInt aIcon, TInt aSize, TUint8* aOut) = 0;
    virtual void GpuDo(TInt aWhat, TInt aArg, const CUiItem* aItem) = 0;
    // the start screen's big headers
    virtual TInt GpuPivots() = 0;
    virtual void GpuPivotName(TInt aI, TDes& aOut) = 0;
    virtual MGpuPage* GpuPivotPage(TInt aI) = 0;     // NULL: its rows are not made yet
    virtual void GpuPivotOn(TInt aI) = 0;
    virtual TBool GpuIdle() = 0;                     // nothing moves: do some waiting work; ETrue: there is more
    virtual void GpuGone(MGpuPage* aPage) = 0;       // slid away: it can be deleted
    virtual void GpuSheetDone(TInt aRow) = 0;        // the menu: row picked or -1
    virtual void GpuTyped(const TDesC& aText) = 0;   // the live keyboard: the text now
    virtual void GpuTextDone(TBool aOk, const TDesC& aText) = 0;
    virtual void GpuLost() = 0;                      // the graphics chip was taken away: build the screens again
    virtual void GpuLog(const TDesC& aText) = 0;
    virtual const TDesC& GpuDataDir() = 0;           // where the app keeps its files
    virtual void GpuMoving() = 0;                    // a frame of a movement: other work waits
    virtual void GpuScreen(TBool aLandscape) = 0;    // turn the phone's screen itself, or back upright
    virtual TBool GpuTurns() = 0;                    // follow the phone when it is turned
    };

class MGpuUi
    {
public:
    virtual void Release() = 0;                      // deletes it
    virtual void Show() = 0;                         // the start screen: the big headers
    virtual void ShowPivot(TInt aPivot) = 0;
    virtual void ShowPlayer() = 0;                   // the watch sheet comes up
    virtual void Push(MGpuPage* aPage, TBool aSlide) = 0;
    virtual void Pop() = 0;                          // the top page slides away
    virtual void PivotsChanged() = 0;                // other headers
    virtual void Refresh() = 0;                      // a page has other rows: draw
    // aLive: types into the search page (GpuTyped); else a line of its own until GpuTextDone
    virtual void Keyboard(const TDesC& aPrompt, const TDesC& aText, TInt aMax, TBool aLive) = 0;
    virtual void Pointer(const TPointerEvent& aEvent) = 0;   // a touch on the video's window (screen position)
    virtual void Hide() = 0;
    virtual TBool Shown() = 0;
    virtual TBool Back() = 0;                        // EFalse: nothing left to close
    virtual void ClosePlayer() = 0;
    virtual TBool PlayerOpen() = 0;
    virtual void SetForeground(TBool aOn) = 0;
    virtual void ModelChanged(TInt aWhat, TInt aFeed) = 0;
    virtual void VolumeChanged() = 0;                // by the keys: show the glass slider
    virtual void CoverReady(const TDesC8& aId, TBool aGone) = 0;    // aGone: there is no such picture
    virtual void Toast(const TDesC& aText) = 0;
    virtual void Sheet(const TDesC& aTitle, const MDesCArray& aRows) = 0;   // aRows lives until GpuSheetDone
    virtual void SheetGone() = 0;
    };

#endif

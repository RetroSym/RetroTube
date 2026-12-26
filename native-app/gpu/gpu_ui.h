// gpu_ui: the screens drawn by the graphics chip: the start screen's big headers with a video flow
// each, the app's pages, and the watch sheet that shrinks to the small player. Upright and turned.
// Every frame draws everything; what can be touched is noted while it is drawn (Hot).
#ifndef GPU_UI_H
#define GPU_UI_H
#include <coecntrl.h>
#include <badesca.h>
#include <sensrvchannel.h>
#include <sensrvdatalistener.h>
#include "gpu_res.h"
#include "gpu_math.h"

struct TScroll
    {
    TReal32 iPos, iVel, iMax, iTo;
    TBool iHeld, iAnim;
    void Reset() { iPos = iVel = 0; iHeld = iAnim = EFalse; }
    void To(TReal32 aTo) { iTo = aTo; iAnim = ETrue; }
    TBool Step(TReal32 aDt);
    };

// a page of the app as it is shown: where its rows are and how far it was scrolled
class CPageView : public CBase
    {
public:
    CPageView(MGpuPage* aPage) : iPage(aPage), iGen(-1), iSideRow(-1), iFPos(1), iFTarget(1) {}
    ~CPageView() { iY.Close(); iSide.Close(); }
    MGpuPage* iPage;
    TInt iGen;                              // of the rows iY was made for
    TScroll iScroll;
    RArray<TReal32> iY;                     // where row i starts; one more: the end
    RArray<TReal32> iSide;                  // how far a row of cards or chips is moved
    TScroll iSideS;                         // the one that moves now: iSideRow
    TInt iSideRow;
    TReal32 iZx, iZy, iZw, iZh;             // the picture it grew out of, iZw 0: it slid in
    TReal32 iFPos, iFVel, iFTarget;         // its cover flow: the video in the middle
    TInt iFMax;
    };

const TUint32 KWhite = 0xFFFFFF;
const TUint32 KRed = 0xFF2A1F;              // the seek line
const TUint32 KOn = 0xFF6A5E;               // red words, readable on the dark page
const TUint32 KInk = 0x14100F;              // words on white
const TUint32 KGrey = 0xA69E9C;
const TUint32 KPageBg = 0x120D0E;
TBool Spring(TReal32& aX, TReal32& aV, TReal32 aTo, TReal32 aSpeed, TReal32 aDt, TReal32 aDone);

class CGpuUi;

// the frame clock: draws while something moves; the buffer swap waits for the screen
class CFrames : public CActive
    {
public:
    CFrames(CGpuUi& aUi) : CActive(EPriorityLow), iUi(aUi) { CActiveScheduler::Add(this); }
    ~CFrames() { Cancel(); }
    void Kick();
private:
    void RunL();
    void DoCancel() {}
    CGpuUi& iUi;
    };

class CGpuUi : public CCoeControl, public MGpuUi, public MGpuKick, public MSensrvDataListener
    {
public:
    static CGpuUi* NewL(MGpuHost& aHost, const TRect& aRect);
    ~CGpuUi();
    TBool Frame();                          // ETrue: something still moves
    // MGpuUi
    void Release() { delete this; }
    void Show();
    void ShowPivot(TInt aPivot);
    void ShowPlayer();
    void Push(MGpuPage* aPage, TBool aSlide);
    void Pop();
    void PivotsChanged();
    void Refresh() { iIdle = ETrue; Kick(); }
    void Keyboard(const TDesC& aPrompt, const TDesC& aText, TInt aMax, TBool aLive);
    void Pointer(const TPointerEvent& aEvent);
    void Hide();
    TBool Shown() { return iShown; }
    TBool Back();
    void ClosePlayer();
    TBool PlayerOpen() { return iPTo > 0; }
    void SetForeground(TBool aOn);
    void ModelChanged(TInt aWhat, TInt aFeed);
    void VolumeChanged();
    void CoverReady(const TDesC8& aId, TBool aGone);
    void Toast(const TDesC& aText);
    void Sheet(const TDesC& aTitle, const MDesCArray& aRows);
    void SheetGone();
    // MGpuKick
    void Kick();
private:
    enum TAct { ANone = 0, AFlow, ASearch, ABar, AStop, AToggle, ANext, APrev, AMore, ASeek, AGlass, ASheet, AList,
                AMenu, AMenuRow, AMenuOut, AVideo, AFull, AFullExit, AQuality, ASheetDown, AWBtn, ATab, AWRow, AWMenu, ADead, ADlStop,
                APage, APRow, APStrip, APFast, APBulk, APBack, APSelAll, APShuffle, APSort, APQuery, APHead, APivot, AAppMenu,
                AKey, AKbOut, AKbClear };
    enum { KPivotMax = 4, KFlowN = 12 };
    enum TGrab { GNone = 0, GFlow, GPage, GSheet, GSeek, GList, GMenu, GDead, GSide, GPivot, GFast, GKey, GGlass };
    enum TTab { TNext = 0, TComments, TAbout };
    struct THot { TInt iAct, iArg; TReal32 x, y, w, h; };
    struct TLine { TPtrC iText; TInt iHead; };          // of the comments or the text about the video; iHead: who wrote it
    CGpuUi(MGpuHost& aHost) : iHost(aHost) {}
    void ConstructL(const TRect& aRect);
    void StartSensorL();
    void Draw(const TRect&) const {}
    void HandlePointerEventL(const TPointerEvent& aEvent);
    void DataReceived(CSensrvChannel& aChannel, TInt aCount, TInt aLost);
    void DataError(CSensrvChannel&, TSensrvErrorSeverity) {}
    void GetDataListenerInterfaceL(TUid, TAny*& aI) { aI = NULL; }
    void Layout();
    void SetTurn(TInt aTurn);
    // full screen video: the phone's screen itself is turned, its player shows a picture best upright
    TBool WantReal() const { return iWantTurn == 1 && iPTo > 0 && iNow.iItem && iNow.iVideo; }
    TBool Land() const { return iGl->W() > iGl->H(); }
    MUiModel& M() const { return iHost.GpuModel(); }
    // drawing
    void Hot(TInt aAct, TInt aArg, TReal32 x, TReal32 y, TReal32 w, TReal32 h);
    void Btn(TInt aIcon, TInt aSize, TReal32 aCx, TReal32 aCy, TUint32 aRgb, TReal32 aAlpha, TInt aAct, TReal32 aHw = 24, TReal32 aHh = 24);
    TBool Pressed(TInt aAct, TInt aArg) const { return iDown && !iMoved && iHot.iAct == aAct && iHot.iArg == aArg; }
    TInt Lines(TInt aFont, const TDesC& aText, TReal32 x, TReal32 y, TReal32 w, TInt aMax, TReal32 aLh, TUint32 aRgb, TReal32 aAlpha, TInt aAlign = 0);
    void Pill(const TDesC& aText, TReal32 aRight, TReal32 aBottom, TUint32 aBg, TReal32 aAlpha);
    void Badge(const CUiItem& it, TReal32 aRight, TReal32 aBottom, TReal32 aAlpha);
    CCover* ItemCover(const CUiItem* aIt, TBool aWant);
    void Art(const CCover* aC, TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aR, TReal32 aAlpha, TBool aSmall);
    void Face(const CCover* aC, const TReal32* aX, const TReal32* aSc, TReal32 aCy, TReal32 aLight, TReal32 aAlpha);
    void Wash(TUint32 aTint, TReal32 aAlpha);
    // pages (gpu_pages.cpp)
    void Measure(CPageView& v);
    void Limit(CPageView& v, TReal32 aHead, TReal32 aRoom);
    TReal32 SideMax(const TGpuRow& r, CPageView& v);
    TReal32 PageEnd(TInt aFlags) const;
    void Chip(const TDesC& aText, TReal32 x, TReal32 y, TReal32 w, TBool aOn, TReal32 aAlpha, TInt aAct, TInt aArg);
    void ArtId(const TDesC8& aId, TUint32 aColor, TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aR, TReal32 aAlpha, TBool aSmall, TBool aWant);
    TReal32 RowH(const TGpuRow& r) const;
    void DrawFlow(CPageView& v, const TGpuRow& r, TReal32 y, TInt aRow, TReal32 aShow);
    void FlowCard(const CUiItem& it, TReal32 aD, TReal32 aCy, TReal32 aShow, TBool aPressed);
    TUint32 PageTint(CPageView& v);
    void FlowTap(CPageView& v, TInt aRow);
    void DrawItemRow(const CUiItem& it, TInt aSel, TReal32 x, TReal32 y, TReal32 w, TInt aAct, TInt aArg, TReal32 aShow);
    void DrawFaces(const TGpuRow& r, TReal32 x, TReal32 y, TInt aRow, TReal32 aShow);
    void DrawCards(const TGpuRow& r, TReal32 x, TReal32 y, TInt aRow, TReal32 aShow);
    void DrawRows(CPageView& v, TInt aFlags, TReal32 x, TReal32 w, TReal32 y0, TReal32 aTop, TReal32 aBottom, TReal32 aShow);
    void DrawSkeleton(TReal32 x, TReal32 w, TReal32 y, TReal32 aBottom, TReal32 aShow);
    void DrawFast(CPageView& v, TInt aFlags, TReal32 aTop, TReal32 aEnd);
    void DrawSelectBar(TInt aFlags);
    void DrawPlainPage(CPageView& v);
    void DrawHeadPage(CPageView& v, TReal32 aOpen);
    void DrawLine(const TGpuHead& h, TReal32 x, TReal32 aRoom, TReal32 aY = 78);
    void DrawHome();
    void DrawLevel(TInt aLevel, TReal32 aOpen);
    void DrawLevels(TReal32 aDt);
    CPageView* PivotView(TInt aI);
    CPageView* TopView();
    void AddLevel(CPageView* v, TBool aSlide);
    void Purge();
    void LetGo();
    TBool StepPages(TReal32 aDt);
    void PivotTo(TReal32 aTo);
    TScroll* PageScroll();
    // keyboard (gpu_keys.cpp)
    TReal32 KeysH() const;
    void HideKeys();
    void Typed();
    void KeyDown(TInt aKey);
    void KeyUp();
    void DrawTyped(const TDesC& aText, const TDesC& aHint, TReal32 x, TReal32 y, TReal32 w, TBool aCursor);
    void DrawKey(TInt aKey, const TDesC& aLabel, TReal32 x, TReal32 y, TReal32 w, TReal32 h);
    void DrawKeys();
    void StepKeys(TInt64 aNow);
    TRect OnScreen(TReal32 x, TReal32 y, TReal32 w, TReal32 h) const;
    // what plays (gpu_watch.cpp)
    void PlaceVideo();
    void Picture(TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aAlpha, TBool aSmall);
    void DrawWatch();
    void DrawBody(TReal32 y, TReal32 aAlpha);
    void DrawControls(TReal32 oy, TReal32 w, TReal32 h);
    void DrawSeek(TReal32 aY, TReal32 aX1, TReal32 aX2, TReal32 aGrow, TReal32 aAlpha);
    void DrawSkip(TReal32 x, TReal32 y, TReal32 w, TReal32 h);
    void DrawGlass();
    void VideoTap();
    TBool StepVideo(TInt64 aNow, TReal32 aDt);
    void BuildLines(TReal32 aW);
    void Turn();
    TBool Moving() const;                   // the video's window has a picture to show
    void DrawMenu();
    void DrawToast(TInt64 aNow);
    TReal32 BarH() const { return KMiniH * iBar; }
    enum { KMiniH = 56 };
    TInt PosMs();
    void Do(TInt aAct, TInt aArg);
    void Hold(TInt aAct, TInt aArg);
    void DragTo(const TPoint& aP, TInt64 aNow);
    void Drop(const TPoint& aP, TInt64 aNow);
    void SeekTo(TReal32 aX);
    void VolTo(const TPoint& aP);
    void SetTick();
    static TInt TickCb(TAny* aSelf);
    void Stats(TInt64 aNow, TInt64 aDrawUs, TBool aMoving);

    MGpuHost& iHost;
    CGl2d* iGl;
    CFrames* iFrames;
    CCovers* iCovers;
    CGpuText* iText;
    CSensrvChannel* iSensor;
    CPeriodic* iTick;                       // the toast and the loading dots need a frame now and then
    TBool iShown, iFg, iLost;
    TInt iTurn, iWantTurn;
    TBool iReal;                            // the phone's screen itself is turned
    TSize iFull;                            // the window upright
    TInt iSens, iForce;                     // how the phone is held; the full screen buttons' own turn until that changes, -1 none
    TInt iTop;                              // the status bar above the window, upright
    TReal32 iShade;                         // 0..1: the page fades in after a turn or a start
    TInt64 iLast;
    // what lies over the start screen: level 1.. of iLev; iNav slides to iNavTo
    RPointerArray<CPageView> iLev;
    CPageView* iPvV[KPivotMax];
    TReal32 iNav, iNavVel;
    TInt iNavTo;
    TReal32 iPv, iPvVel, iPvTo;             // the header shown; runs past both ends, the headers go round
    TInt iPvN;
    TBool iHotOn, iWantCovers, iIdle;
    CPageView* iFlow;                       // whose flow the finger holds
    TInt iMoreRow;                          // "Load more" came into sight
    TInt64 iMoreT;
    TReal32 iFast;                          // the fast scroll bar shows
    TReal32 iZoomX, iZoomY, iZoomW, iZoomH; // the picture under the finger
    TScroll* iVS;                           // what the finger scrolls, down and sideways
    TScroll* iHS;
    // keyboard
    TReal32 iKb, iKbVel, iKbTo;
    TBool iKbLive, iKbShift, iKbNum;
    TInt iKbKey, iKbMax;                    // the key held, 0 none
    TInt64 iKbRep;
    TBuf<128> iKbText;
    TBuf<64> iKbPrompt;
    // video
    TRect iVideo;
    TReal32 iCtl;                           // full screen: the controls over the picture
    TBool iCtlOn;
    TInt64 iCtlT;                           // last touched
    TInt64 iTapT, iSkipT;                   // the last tap on the picture; the last jump of 10 s
    TInt iTapSide, iSkip;                   // -1 left, 1 right, 0 middle; seconds jumped in this row of taps
    TReal32 iSkipA;
    TBool iSkipDue;                         // the jump is sent once the taps stop
    // the volume slider the keys bring up
    TReal32 iGlass, iGlY, iGlH, iVolShow;
    TInt64 iGlassT;
    TInt iVolSent;
    // what plays: refreshed for every frame and touch
    TGpuWatch iNow;
    HBufC8* iCurId;
    TReal32 iBar;                           // 0..1: the small player is there
    TReal32 iP, iPVel, iPTo;                // 0 small, 1 the whole sheet
    TReal32 iSx, iSy, iSw, iSh;             // the tapped picture the sheet grows out of, iSw 0: the small player
    TScroll iList;                          // what is under the picture
    TInt iTab;
    TReal32 iSeekGrow;
    TInt iSeekMs;
    TInt64 iSeekT;                          // until then the slider stays where the finger left it
    TReal32 iSeekX1, iSeekX2;
    RArray<TLine> iLines;
    TReal32 iLinesW;
    TInt iLinesGen, iLinesTab;
    // the menu
    TBool iMenuOn;
    TReal32 iMenu, iMenuVel;
    HBufC* iMenuTitle;
    CDesCArrayFlat* iMenuRows;
    TScroll iMenuScroll;
    // toast
    TBuf<100> iToast;
    TInt64 iToastEnd;
    // touch
    RArray<THot> iHots;
    THot iHot;
    TBool iDown, iMoved, iHeld;
    TInt iGrab;
    TPoint iDownPt, iLastPt;
    TInt64 iDownT;
    TReal32 iDownAt;                        // what the finger holds, when it took it
    TReal32 iPress;
    TInt64 iTrailT[6];
    TPoint iTrailP[6];
    TInt iTrail;
    void Velocity(TInt64 aNow, TReal32& aVx, TReal32& aVy) const;
    // frame statistics
    TInt iStN, iStSlow, iStRuns;
    TInt64 iStStart, iStLast, iStWorst, iStDraw;
    };
#endif

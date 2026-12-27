// gpu_ui: see gpu_ui.h
#include <eikenv.h>
#include <e32math.h>
#include <sensrvchannelfinder.h>
#include <sensrvorientationsensor.h>
#include "gpu_ui.h"
#include "gpu_log.h"
#include "ui_gfx.h"

const TReal32 KStep = 200;                  // finger travel for one video of the flow
const TInt KHoldUs = 500000;
const TReal32 KMenuH = 50;

class TCut : public TDes16Overflow { void Overflow(TDes16&) {} };

void GpuLogF(MGpuHost& aHost, TRefByValue<const TDesC> aFmt, ...)
    {
    TBuf<240> t;
    VA_LIST l;
    VA_START(l, aFmt);
    TCut cut;
    t.AppendFormatList(aFmt, l, &cut);
    VA_END(l);
    aHost.GpuLog(t);
    }

// critically damped spring: exact for any frame time, so a slow frame never makes it jump about
TBool Spring(TReal32& aX, TReal32& aV, TReal32 aTo, TReal32 aSpeed, TReal32 aDt, TReal32 aDone)
    {
    if (aX == aTo && aV == 0) return EFalse;
    TReal32 y = aX - aTo;
    TReal e;
    Math::Exp(e, -aSpeed * aDt);
    TReal32 c = aV + aSpeed * y;
    aX = aTo + (y + c * aDt) * (TReal32)e;
    aV = (aV - aSpeed * c * aDt) * (TReal32)e;
    if (Abs(aX - aTo) < aDone && Abs(aV) < aDone * 10) { aX = aTo; aV = 0; }
    return ETrue;
    }

TBool TScroll::Step(TReal32 aDt)
    {
    if (iHeld) return ETrue;
    if (iAnim)
        {
        if (Spring(iPos, iVel, Lim(iTo, 0, iMax), 8, aDt, 0.3f)) return ETrue;
        iAnim = EFalse;
        return EFalse;
        }
    if (iPos < 0) return Spring(iPos, iVel, 0, 14, aDt, 0.3f);
    if (iPos > iMax) return Spring(iPos, iVel, iMax, 14, aDt, 0.3f);
    if (iVel == 0) return EFalse;
    TReal e;
    Math::Exp(e, -2.4 * aDt);
    iPos += iVel * aDt;
    iVel *= (TReal32)e;
    if (Abs(iVel) < 12) iVel = 0;
    return ETrue;
    }

void CFrames::Kick()
    {
    if (IsActive()) return;
    iStatus = KRequestPending;
    SetActive();
    TRequestStatus* s = &iStatus;
    User::RequestComplete(s, KErrNone);
    }

void CFrames::RunL() { if (iUi.Frame()) Kick(); }

// ------------------------------------------------------------------ life
CGpuUi* CGpuUi::NewL(MGpuHost& aHost, const TRect& aRect)
    {
    CGpuUi* s = new (ELeave) CGpuUi(aHost);
    CleanupStack::PushL(s);
    s->ConstructL(aRect);
    CleanupStack::Pop(s);
    return s;
    }

void CGpuUi::ConstructL(const TRect& aRect)
    {
    CreateWindowL();
    Window().SetRequiredDisplayMode(EColor16MU);
    EnableDragEvents();
    // The surface has the whole screen's height. Upright the window starts under the status bar and its
    // last rows lie below the screen; turned it moves up over the bar. So no new surface is needed.
    iTop = aRect.iTl.iY;
    SetExtent(aRect.iTl, TSize(aRect.Width(), aRect.iBr.iY));
    TInt64 t = NowUs();
    iFull = Size();
    iGl = CGl2d::NewL(iHost, Window(), iFull);
    iGl->SetBelow(iTop);
    TInt64 t1 = NowUs();
    iText = CGpuText::NewL(iHost, *this, *iGl);
    iCovers = CCovers::NewL(iHost, *this);
    iFrames = new (ELeave) CFrames(*this);
    iTick = CPeriodic::NewL(CActive::EPriorityLow);
    iVolShow = M().VolumePermille() / 1000.0f;
    iMoreRow = -1;
    iForce = -1;
    iPvN = iHost.GpuPivots();
    iFg = ETrue;
    MakeVisible(EFalse);
    ActivateL();
    Layout();
    TInt e = 0;
    if (iHost.GpuTurns()) { TRAP(e, StartSensorL()); }
    GpuLogF(iHost, _L("gpu: %dx%d, GL %d ms, all %d ms, turning %d (%d)"), Size().iWidth, Size().iHeight,
            (TInt)(t1 - t) / 1000, (TInt)(NowUs() - t) / 1000, iSensor != NULL, e);
    }

CGpuUi::~CGpuUi()
    {
    if (!iVideo.IsEmpty()) iHost.GpuPlaceVideo(TRect(), 0);
    if (iReal) iHost.GpuScreen(EFalse);
    if (iSensor) { iSensor->StopDataListening(); iSensor->CloseChannel(); delete iSensor; }
    delete iTick;
    delete iFrames;
    delete iCovers;                         // before the painter: they free their textures
    delete iText;
    delete iGl;
    delete iCurId;
    delete iMenuTitle;
    delete iMenuRows;
    iLines.Close();
    iHots.Close();
    iLev.ResetAndDestroy();                 // the pages themselves belong to the app
    iLev.Close();
    for (TInt i = 0; i < KPivotMax; i++) delete iPvV[i];
    }

void CGpuUi::Kick() { if (iFrames) iFrames->Kick(); }

void CGpuUi::SetTurn(TInt aTurn)
    {
    TBool real = WantReal();                // the pages turn by themselves, that is quicker
    if (real != iReal)
        {
        iReal = real;
        iHost.GpuScreen(real);
        SetExtent(TPoint(0, real ? 0 : iTop), real ? TSize(iFull.iHeight, iFull.iWidth) : iFull);
        TRAPD(e, iGl->ResizeL(Window(), Size()));
        GpuLogF(iHost, _L("gpu: screen turned %d, %dx%d (%d)"), real, Size().iWidth, Size().iHeight, e);
        if (e != KErrNone) { iLost = ETrue; iHost.GpuLost(); return; }
        iGl->SetBelow(real ? 0 : iTop);
        }
    iTurn = aTurn;
    iGl->SetTurn(real ? 0 : aTurn);
    if (!real) SetPosition(TPoint(0, aTurn ? 0 : iTop));
    if (aTurn) Window().SetOrdinalPosition(0);
    for (TInt i = 0; i < iLev.Count(); i++) iLev[i]->iZw = 0;      // the pictures they grew out of are elsewhere now
    iSw = 0;
    iCtlOn = ETrue;                         // so that the way back is in sight
    iCtlT = NowUs();
    Layout();
    }

void CGpuUi::Layout() { iLinesW = 0; }

void CGpuUi::Show()
    {
    if (iShown) return;
    iIdle = ETrue;
    iShade = 0.3f;
    iShown = ETrue;
    iLast = 0;
    MakeVisible(ETrue);
    ModelChanged(EChgPlayer, -1);
    Kick();
    }

void CGpuUi::ShowPlayer()
    {
    iHost.GpuWatch(iNow);
    if (!iShown || !iNow.iItem) return;
    if (iPTo <= 0)
        {
        // the picture that was tapped grows into the sheet's
        iSw = iP <= 0 ? iZoomW : 0;
        iSx = iZoomX; iSy = iZoomY; iSh = iZoomH;
        }
    iZoomW = 0;
    iPTo = 1;
    iList.Reset();
    HideKeys();
    SetTick();
    Kick();
    }

void CGpuUi::Hide()
    {
    if (!iShown) return;
    iShown = EFalse;
    LetGo();
    HideKeys();
    iKb = 0;
    iP = iPTo = iPVel = 0;
    if (!iVideo.IsEmpty()) { iVideo = TRect(); iHost.GpuPlaceVideo(iVideo, 0); }
    MakeVisible(EFalse);
    SetTick();
    }

void CGpuUi::ClosePlayer() { iPTo = 0; iSw = 0; Kick(); }

TBool CGpuUi::Back()
    {
    if (!iShown) return EFalse;
    if (iMenuOn) { iHost.GpuSheetDone(-1); return ETrue; }
    if (iKbTo > 0) { HideKeys(); return ETrue; }
    if (iPTo > 0)
        {
        if (Land() && iForce > 0) Do(AFullExit, 0);
        else ClosePlayer();
        return ETrue;
        }
    return EFalse;                          // the app knows its pages
    }

void CGpuUi::SetForeground(TBool aOn)
    {
    iFg = aOn;
    iLast = 0;
    LetGo();
    SetTick();
    if (aOn) Kick();
    }

// frames that nothing else asks for
void CGpuUi::SetTick()
    {
    TBool want = iShown && iFg && (iToast.Length() || iCovers->Waiting() || iGlassT || (iPTo > 0 &&
        (iNow.iState == EUiLoading ||       // its dots: on a timer, so that waiting work gets its turn
         (iCtlOn && iNow.iState == EUiPlaying))));
    if (want == iTick->IsActive()) return;
    if (want) iTick->Start(150000, 150000, TCallBack(TickCb, this));
    else iTick->Cancel();
    }

TInt CGpuUi::TickCb(TAny* aSelf)
    {
    static_cast<CGpuUi*>(aSelf)->Kick();
    return 1;
    }

void CGpuUi::Toast(const TDesC& aText)
    {
    iToast.Copy(aText.Left(iToast.MaxLength()));
    iToastEnd = NowUs() + 2500000;
    SetTick();
    Kick();
    }

// ------------------------------------------------------------------ what the app tells
void CGpuUi::CoverReady(const TDesC8& aId, TBool aGone)
    {
    iCovers->Arrived(aId, aGone);
    Kick();
    }

void CGpuUi::ModelChanged(TInt aWhat, TInt)
    {
    if (!iShown) return;
    iHost.GpuWatch(iNow);
    TPtrC8 id(iNow.iItem ? TPtrC8(*iNow.iItem->iId) : TPtrC8());
    if (!iCurId || *iCurId != id)
        {
        delete iCurId;
        iCurId = id.Alloc();
        iSeekT = 0;
        iSkipDue = EFalse;
        iTab = TNext;
        iList.Reset();
        aWhat |= EChgWatch;
        }
    if (aWhat & EChgWatch) { iLines.Reset(); iLinesW = 0; }     // they point into the app's texts
    SetTick();
    Kick();
    }

void CGpuUi::VolumeChanged()
    {
    if (iGrab != GGlass) iGlassT = NowUs();
    SetTick();
    Kick();
    }

// ------------------------------------------------------------------ pieces
void CGpuUi::Hot(TInt aAct, TInt aArg, TReal32 x, TReal32 y, TReal32 w, TReal32 h)
    {
    if (!iHotOn || w <= 0 || h <= 0) return;
    THot t = { aAct, aArg, x + iGl->Shift(), y, w, h };
    iHots.Append(t);
    }

void CGpuUi::Btn(TInt aIcon, TInt aSize, TReal32 aCx, TReal32 aCy, TUint32 aRgb, TReal32 aAlpha, TInt aAct, TReal32 aHw, TReal32 aHh)
    {
    TBool p = iDown && iHot.iAct == aAct && !iMoved;
    iText->Icon(aIcon, aSize, aCx, aCy, aRgb, aAlpha * (p ? 1 - 0.35f * iPress : 1), p ? 1 - 0.14f * iPress : 1);
    if (aAlpha > 0.5f) Hot(aAct, 0, aCx - aHw, aCy - aHh, aHw * 2, aHh * 2);
    }

CCover* CGpuUi::ItemCover(const CUiItem* aItem, TBool aWant)
    {
    if (!aItem || !aItem->iThumb) return NULL;
    CCover* c = iCovers->Get(*aItem->iThumb, aWant);
    return c && c->iState != CCover::EFailed ? c : NULL;
    }

// up to aMax lines from aY down, the last one cut; how many there were
TInt CGpuUi::Lines(TInt aFont, const TDesC& aText, TReal32 x, TReal32 y, TReal32 w, TInt aMax, TReal32 aLh, TUint32 aRgb, TReal32 aAlpha, TInt aAlign)
    {
    TPtrC t(aText);
    TInt k = 0;
    for (; k < aMax && t.Length(); k++)
        {
        TInt cut = k == aMax - 1 ? t.Length() : iText->Break(aFont, t, w);
        iText->Draw(aFont, t.Left(cut), x, y + k * aLh, aRgb, aAlpha, w, aAlign);
        t.Set(t.Mid(cut));
        while (t.Length() && t[0] == ' ') t.Set(t.Mid(1));
        }
    return k;
    }

void CGpuUi::Pill(const TDesC& aText, TReal32 aRight, TReal32 aBottom, TUint32 aBg, TReal32 aAlpha)
    {
    TReal32 w = iText->Width(EFTiny, aText) + 10;
    iGl->Rect(iGl->White(), aRight - w, aBottom - 18, w, 18, aBg, aBg, (aBg ? 0.95f : 0.72f) * aAlpha, 4, 1.4f);
    iText->Draw(EFTiny, aText, aRight - w / 2, aBottom - 9, KWhite, aAlpha, 0, CGpuText::ECentre);
    }

// on the picture's corner: how long, or LIVE
void CGpuUi::Badge(const CUiItem& it, TReal32 aRight, TReal32 aBottom, TReal32 aAlpha)
    {
    if (aAlpha <= 0.01f) return;
    if (it.iDurSecs > 0)
        {
        TBuf<16> d;
        GpuTime(it.iDurSecs * 1000, d);
        Pill(d, aRight, aBottom, 0, aAlpha);
        }
    else if (it.iBadge && it.iBadge->Length()) Pill(*it.iBadge, aRight, aBottom, *it.iBadge == _L("LIVE") ? 0xD9271D : 0, aAlpha);
    }

// the page: the video's own colour from the top, fading into the dark
void CGpuUi::Wash(TUint32 aTint, TReal32 aAlpha)
    {
    TReal32 w = iGl->W(), h = iGl->H(), m = (TInt)(h * 0.78f);
    iGl->Rect(iGl->White(), 0, 0, w, m, aTint, KPageBg, aAlpha, 0, 0.01f);
    iGl->Rect(iGl->White(), 0, m, w, h - m, KPageBg, KPageBg, aAlpha, 0, 0.01f);
    }

void CGpuUi::Art(const CCover* aC, TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aR, TReal32 aAlpha, TBool aSmall)
    {
    TReal32 fade = aC && aC->iTex ? aC->iFade : 0;
    if (fade < 1)
        {
        // over its colour once that is known
        TUint32 c = aC && aC->iTex ? aC->iTint : 0x2E2A2A;
        iGl->Rect(iGl->White(), x, y, w, h, c, c, aAlpha, aR, 1.4f);
        }
    if (fade <= 0) return;
    // fills the box, cut where the shapes differ
    TReal32 uv[4] = { 1, 1, 0, 0 }, have = aC->iSquare ? 1 : 16 / 9.0f, want = w / Max((TReal32)1, h);
    if (have > want * 1.01f) { uv[0] = want / have; uv[2] = (1 - uv[0]) / 2; }
    else if (want > have * 1.01f) { uv[1] = have / want; uv[3] = (1 - uv[1]) / 2; }
    iGl->Rect(aSmall ? aC->iSmall : aC->iTex, x, y, w, h, KWhite, KWhite, fade * aAlpha, aR, 1.4f, uv);
    }

void GpuTime(TInt aMs, TDes& aOut)
    {
    TInt s = Max(0, aMs / 1000);
    if (s >= 3600) aOut.AppendFormat(_L("%d:%02d:%02d"), s / 3600, s / 60 % 60, s % 60);
    else aOut.AppendFormat(_L("%d:%02d"), s / 60, s % 60);
    }

// ------------------------------------------------------------------ menu and toast
void CGpuUi::Sheet(const TDesC& aTitle, const MDesCArray& aRows)
    {
    delete iMenuTitle; iMenuTitle = aTitle.Alloc();
    delete iMenuRows; iMenuRows = NULL;
    TRAPD(e, iMenuRows = new (ELeave) CDesCArrayFlat(8);
             for (TInt i = 0; i < aRows.MdcaCount(); i++) iMenuRows->AppendL(aRows.MdcaPoint(i).Left(120)));
    if (e != KErrNone) { iHost.GpuSheetDone(-1); return; }
    iMenuOn = ETrue;
    iMenuVel = 0;
    iMenuScroll.Reset();
    LetGo();
    Kick();
    }

void CGpuUi::SheetGone()
    {
    iMenuOn = EFalse;
    LetGo();
    Kick();
    }

void CGpuUi::DrawMenu()
    {
    if (iMenu <= 0 || !iMenuRows) return;
    TReal32 w = iGl->W(), h = iGl->H(), m = Clamp01(iMenu);
    TInt n = iMenuRows->MdcaCount();
    iGl->Rect(iGl->White(), 0, 0, w, h, 0, 0, 0.62f * m, 0, 0.01f);
    TReal32 sw = Min(w, (TReal32)400), x = (w - sw) / 2, head = 58;
    TReal32 vh = Min(n * KMenuH, h - 72 - head), sh = head + vh + 12, y = h - sh * m;
    iMenuScroll.iMax = Max((TReal32)0, n * KMenuH - vh);
    if (iMenuOn) { Hot(AMenuOut, 0, 0, 0, w, h); Hot(AMenu, 0, x, y, sw, sh); }
    iGl->Shadow(x, y, sw, sh, 24, 0.5f);
    iGl->Rect(iGl->White(), x, y, sw, sh + 20, 0x2C2423, 0x1E1817, 1, 14, 1.4f);
    if (iMenuTitle) iText->Draw(EFRowB, *iMenuTitle, x + 22, y + 32, KWhite, 1, sw - 44);
    TReal32 y0 = y + head;
    iGl->Clip(x, y0, sw, vh);
    for (TInt i = 0; i < n; i++)
        {
        TReal32 yy = y0 + i * KMenuH - iMenuScroll.iPos;
        if (yy < y0 - KMenuH || yy > y0 + vh) continue;
        if (Pressed(AMenuRow, i)) iGl->Rect(iGl->White(), x + 8, yy, sw - 16, KMenuH, KWhite, KWhite, 0.12f * iPress, 8);
        TPtrC t(iMenuRows->MdcaPoint(i)), val;
        TInt tab = t.Locate('\t');           // "Name<tab>value"
        if (tab >= 0) { val.Set(t.Mid(tab + 1)); t.Set(t.Left(tab)); }
        TReal32 vw = val.Length() ? iText->Width(EFRow, val) : 0;
        if (vw > sw * 0.55f)
            {
            iText->Draw(EFTiny, t, x + 22, yy + 14, 0x8C8C90, 1, sw - 44);
            iText->Draw(EFSub, val, x + 22, yy + 33, 0xF2F2F2, 1, sw - 44);
            t.Set(KNullDesC);
            vw = 0;
            }
        iText->Draw(EFRow, t, x + 22, yy + KMenuH / 2, 0xF2F2F2, 1, sw - 56 - vw);
        if (vw) iText->Draw(EFRow, val, x + sw - 22 - vw, yy + KMenuH / 2, KOn, 1, vw + 1);
        if (iMenuOn) Hot(AMenuRow, i, x, Max(yy, y0), sw, Min(yy + KMenuH, y0 + vh) - Max(yy, y0));
        }
    iGl->NoClip();
    }

void CGpuUi::DrawToast(TInt64 aNow)
    {
    if (!iToast.Length()) return;
    if (aNow > iToastEnd) { iToast.Zero(); SetTick(); return; }
    TReal32 a = Clamp01((TReal32)(TInt)(iToastEnd - aNow) / 250000);
    TReal32 w = iGl->W(), tw = Min(iText->Width(EFSub, iToast), w - 60), y = iGl->H() - 50 - (iP > 0.5f ? 0 : BarH());
    iGl->Rect(iGl->White(), w / 2 - tw / 2 - 16, y, tw + 32, 36, 0x3A3A3E, 0x303034, 0.96f * a, 18, 1.4f);
    iText->Draw(EFSub, iToast, w / 2, y + 18, KWhite, a, tw, CGpuText::ECentre);
    }

// ------------------------------------------------------------------ a frame
TBool CGpuUi::Frame()
    {
    if (!iShown || !iFg || iLost) { iLast = 0; return EFalse; }
    TInt64 now = NowUs();
    TReal32 dt = iLast ? (TReal32)(TInt)(now - iLast) / 1000000 : 0.016f;
    if (dt > 0.05f) dt = 0.05f;             // after a pause: no leap
    iLast = now;
    if (iDown && !iMoved && !iHeld && iGrab == GNone && now - iDownT > KHoldUs)
        {
        iHeld = ETrue;
        TInt act = iHot.iAct, arg = iHot.iArg;
        Hold(act, arg);                     // may bring up the menu and wait for it
        if (!iShown) return EFalse;
        now = NowUs();
        iStN = 0;                           // that wait is no stutter
        }
    iHost.GpuWatch(iNow);
    TBool moving = iDown;
    if (!iNow.iItem && iPTo > 0) { iPTo = 0; iSw = 0; }
    if (iGrab != GSheet && Spring(iP, iPVel, iPTo, 13, dt, 0.0012f)) moving = ETrue;
    if (iP >= 1 && iPTo >= 1) iSw = 0;      // it goes down to the small player
    if (Ease(iBar, iNow.iItem ? 1 : 0, 12, dt)) moving = ETrue;
    if (Spring(iNav, iNavVel, iNavTo, 13, dt, 0.0012f)) moving = ETrue;
    else if (iLev.Count() > iNavTo) Purge();
    if (iGrab != GPivot && Spring(iPv, iPvVel, iPvTo, 13, dt, 0.0012f)) moving = ETrue;
    if (Spring(iKb, iKbVel, iKbTo, 16, dt, 0.002f)) moving = ETrue;
    StepKeys(now);
    if (StepPages(dt)) moving = ETrue;
    if (Spring(iMenu, iMenuVel, iMenuOn ? 1 : 0, 16, dt, 0.002f)) moving = ETrue;
    if (Ease(iPress, iDown && !iMoved ? 1 : 0, 18, dt)) moving = ETrue;
    if (Ease(iSeekGrow, iGrab == GSeek ? 1 : 0, 16, dt)) moving = ETrue;
    if (StepVideo(now, dt)) moving = ETrue;
    if (iGrab != GGlass && Ease(iVolShow, M().VolumePermille() / 1000.0f, 14, dt)) moving = ETrue;
    if (iList.Step(dt)) moving = ETrue;
    if (iMenuScroll.Step(dt)) moving = ETrue;
    if (iCovers->Step(dt)) moving = ETrue;
    if (iWantTurn != iTurn || WantReal() != iReal)
        {
        iShade -= dt * 9;                   // out, turn, in
        if (iShade <= 0) { iShade = 0; SetTurn(iWantTurn); if (iLost) return EFalse; }
        moving = ETrue;
        }
    else if (iShade < 1) { iShade = Min((TReal32)1, iShade + dt * 5); moving = ETrue; }

    iHots.Reset();
    iHotOn = iWantCovers = ETrue;
    iMoreRow = -1;
    if (iNow.iItem) ItemCover(iNow.iItem, ETrue);       // what plays loads first
    PlaceVideo();                           // first: the frame leaves a hole for it
    iGl->Begin();
    if (iP < 1) DrawLevels(dt);
    DrawWatch();
    DrawKeys();
    DrawMenu();
    DrawToast(now);
    DrawGlass();
    if (iShade < 1) iGl->Rect(iGl->White(), 0, 0, iGl->W(), iGl->H(), 0, 0, 1 - iShade, 0, 0.01f);
    TInt64 drawn = NowUs() - now;
    TInt e = iGl->End();
    if (e != KErrNone)
        {
        GpuLogF(iHost, _L("gpu: swap failed 0x%x"), e);
        iLost = ETrue;
        iHost.GpuLost();
        return EFalse;
        }
    iCovers->Pump(now);
    SetTick();
    iText->Pump();
    if (moving) iHost.GpuMoving();
    Stats(now, drawn, moving);
    CPageView* top = TopView();
    if (iMoreRow >= 0 && now > iMoreT && top && top->iPage && iP <= 0)
        {
        iMoreT = now + 3000000;             // it failed: not again at once
        top->iPage->GpuAct(EGaRow, iMoreRow, 0);
        }
    if (moving) return ETrue;
    iLast = 0;
    if (!iIdle) return EFalse;
    iIdle = iHost.GpuIdle();                // pages that are made ahead, one at a time
    return iIdle;
    }

// a line per movement that stuttered, and for every 20th of the others
void CGpuUi::Stats(TInt64 aNow, TInt64 aDrawUs, TBool aMoving)
    {
    if (iStN) { TInt64 gap = aNow - iStLast; if (gap > iStWorst) iStWorst = gap; if (gap > 25000) iStSlow++; }
    else { iStStart = aNow; iStWorst = iStDraw = 0; iStSlow = 0; }
    iStLast = aNow;
    iStN++;
    iStDraw += aDrawUs;
    if (aMoving && iStN < 600) return;
    TInt ms = (TInt)((aNow - iStStart) / 1000);
    if (iStN > 10 && (iStWorst > 34000 || iStRuns++ % 20 == 0))
        GpuLogF(iHost, _L("gpu: %d frames in %d ms = %d fps, worst gap %d ms, over 25 ms %d, draw avg %d us, sheet %d page %d"),
            iStN, ms, ms ? (iStN - 1) * 1000 / ms : 0, (TInt)(iStWorst / 1000), iStSlow, (TInt)(iStDraw / iStN), iP > 0, iNav > 0);
    iStN = 0;
    }

// ------------------------------------------------------------------ touch
void CGpuUi::Velocity(TInt64 aNow, TReal32& aVx, TReal32& aVy) const
    {
    // speed over the last 120 ms; a finger that rested before lifting throws nothing
    aVx = aVy = 0;
    TInt i = 0;
    while (i < iTrail && aNow - iTrailT[i] > 120000) i++;
    if (i >= iTrail - 1) return;
    TInt us = (TInt)(iTrailT[iTrail - 1] - iTrailT[i]);
    if (us <= 0) return;
    aVx = (iTrailP[iTrail - 1].iX - iTrailP[i].iX) * 1000000.0f / us;
    aVy = (iTrailP[iTrail - 1].iY - iTrailP[i].iY) * 1000000.0f / us;
    }

void CGpuUi::SeekTo(TReal32 aX)
    {
    iSeekMs = (TInt)(Clamp01((aX - iSeekX1) / Max((TReal32)1, iSeekX2 - iSeekX1)) * iNow.iLenMs);
    }

// the phone has eleven steps; the slider itself follows the finger
void CGpuUi::VolTo(const TPoint& aP)
    {
    iVolShow = Clamp01(1 - (aP.iY - iGlY) / Max((TReal32)1, iGlH));
    TInt step = (TInt)(iVolShow * 10 + 0.5f);
    if (step == iVolSent) return;
    iVolSent = step;
    M().Command(ECmdVolumeTo, NULL, step);
    }

void CGpuUi::HandlePointerEventL(const TPointerEvent& aEvent)
    {
    if (!iShown) return;
    TPoint p = iGl->ToLayout(aEvent.iPosition);
    TInt64 now = NowUs();
    iCtlT = now;
    switch (aEvent.iType)
        {
    case TPointerEvent::EButton1Down:
        {
        iDown = ETrue;
        iMoved = iHeld = EFalse;
        iGrab = GNone;
        iDownPt = iLastPt = p;
        iDownT = now;
        iTrail = 0;
        iPress = 0.25f;                     // answers in the very next frame
        iHot.iAct = ANone;
        iZoomW = 0;
        for (TInt i = iHots.Count() - 1; i >= 0; i--)
            {
            const THot& h = iHots[i];
            if (p.iX >= h.x && p.iX < h.x + h.w && p.iY >= h.y && p.iY < h.y + h.h) { iHot = h; break; }
            }
        TInt a = iHot.iAct;
        // a finger stops what glides under it; that touch is no tap
        CPageView* top = TopView();
        TBool page = a == APage || a == APRow || a == ADlStop || a == APStrip || a == AFlow, list = a == AList || a == AWRow || a == AWMenu || a == AWBtn || a == ATab;
        TScroll* s = a == AMenu || a == AMenuRow ? &iMenuScroll : (list ? &iList : (page ? PageScroll() : NULL));
        if (s && Abs(s->iVel) > 30 && !s->iAnim) { s->iVel = 0; iHot.iAct = page ? APage : (list ? AList : AMenu); iHot.iArg = 0; }
        if (s) s->iAnim = EFalse;
        s = (a == APRow || a == APStrip) && top && top->iSideRow == iHot.iArg >> 6 ? &top->iSideS : NULL;
        if (s && Abs(s->iVel) > 30) { s->iVel = 0; iHot.iAct = APStrip; }
        if (a == ASeek) { iGrab = GSeek; iSeekT = 0; SeekTo(p.iX); }
        else if (a == AGlass) { iGrab = GGlass; iVolSent = -1; VolTo(p); }
        else if (a == AKey) { iGrab = GKey; KeyDown(iHot.iArg); }
        else if (a == APFast && top) { iGrab = GFast; iDownAt = top->iScroll.iPos; top->iScroll.iVel = 0; }
        break;
        }
    case TPointerEvent::EDrag:
        if (!iDown) break;
        if (iTrail == 6) { for (TInt i = 1; i < 6; i++) { iTrailT[i - 1] = iTrailT[i]; iTrailP[i - 1] = iTrailP[i]; } iTrail = 5; }
        iTrailT[iTrail] = now;
        iTrailP[iTrail++] = p;
        DragTo(p, now);
        break;
    case TPointerEvent::EButton1Up:
        if (!iDown) break;
        iDown = EFalse;
        Kick();
        Drop(p, now);                       // last: it may open a menu and wait for it
        break;
    default:
        break;
        }
    Kick();
    }

// 0 inside, a third of the way past an end
static TReal32 Rubber(TReal32 v, TReal32 aMax)
    {
    return v < 0 ? v * 0.35f : (v > aMax ? aMax + (v - aMax) * 0.35f : v);
    }

void CGpuUi::DragTo(const TPoint& p, TInt64 /*aNow*/)
    {
    TInt a = iHot.iAct;
    if (iGrab == GNone && !iHeld)
        {
        TInt dx = p.iX - iDownPt.iX, dy = p.iY - iDownPt.iY;
        if (Abs(dx) < 8 && Abs(dy) < 8) return;
        iMoved = ETrue;
        TBool side = Abs(dx) > Abs(dy);
        iDownPt = p;                        // no jump when it starts to move
        CPageView* top = TopView();
        TInt row = iHot.iArg >> 6;
        iGrab = GDead;
        if (a == ADead || a == AKbOut || a == AMenuOut) {}
        else if (a == AMenu || a == AMenuRow) { iGrab = GMenu; iDownAt = iMenuScroll.iPos; iMenuScroll.iHeld = ETrue; }
        else if (iP > 0.5f)
            {
            TBool list = a == AList || a == AWRow || a == AWMenu || a == AWBtn || a == ATab;
            if (side) {}
            else if (list && (dy < 0 || iList.iPos > 0.5f)) { iGrab = GList; iDownAt = iList.iPos; iList.iHeld = ETrue; iList.iAnim = EFalse; }
            else { iGrab = GSheet; iDownAt = iP; iSw = 0; }     // down: it shrinks to the small player
            }
        else if (iP > 0) {}
        else if (a == ABar || a == AToggle || a == AStop) { if (!side && dy < 0) { iGrab = GSheet; iDownAt = iP; iSw = 0; } }
        else if (side && a == AFlow && top) { iGrab = GFlow; iFlow = top; iDownAt = top->iFPos; top->iFVel = 0; }
        else
            {
            if (side && top && top->iPage && (a == APRow || a == APStrip) && row < top->iSide.Count())
                {
                TGpuRow r;
                top->iPage->GpuRow(row, r);
                TReal32 mx = r.iKind == EGrCards || r.iKind == EGrChips || r.iKind == EGrFaces ? SideMax(r, *top) : 0;
                if (mx > 0)
                    {
                    if (top->iSideRow != row)
                        {
                        if (top->iSideRow >= 0) top->iSide[top->iSideRow] = Lim(top->iSideS.iPos, 0, top->iSideS.iMax);
                        top->iSideS.Reset();
                        top->iSideRow = row;
                        top->iSideS.iPos = top->iSide[row];
                        }
                    top->iSideS.iMax = mx;
                    iGrab = GSide;
                    iHS = &top->iSideS;
                    iDownAt = iHS->iPos;
                    iHS->iHeld = ETrue;
                    iHS->iAnim = EFalse;
                    }
                }
            if (iGrab == GDead && side && iNavTo == 0) { iGrab = GPivot; iDownAt = iPv; iPvVel = 0; }
            else if (!side && top && a != APBulk) { iGrab = GPage; iVS = &top->iScroll; iDownAt = iVS->iPos; iVS->iHeld = ETrue; iVS->iAnim = EFalse; HideKeys(); }
            }
        }
    iLastPt = p;
    switch (iGrab)
        {
    case GFlow: iFlow->iFPos = Rubber(iDownAt - (p.iX - iDownPt.iX) / KStep, iFlow->iFMax); break;
    case GPage: if (iVS) iVS->iPos = Rubber(iDownAt - (p.iY - iDownPt.iY), iVS->iMax); break;
    case GList: iList.iPos = Rubber(iDownAt - (p.iY - iDownPt.iY), iList.iMax); break;
    case GMenu: iMenuScroll.iPos = Rubber(iDownAt - (p.iY - iDownPt.iY), iMenuScroll.iMax); break;
    case GSheet: iP = Lim(iDownAt - (TReal32)(p.iY - iDownPt.iY) / (iGl->H() - KMiniH), 0, 1); break;
    case GSide: if (iHS) iHS->iPos = Rubber(iDownAt - (p.iX - iDownPt.iX), iHS->iMax); break;
    case GPivot: iPv = iDownAt - (TReal32)(p.iX - iDownPt.iX) / iGl->W(); break;
    case GFast:
        {
        CPageView* v = TopView();
        if (!v) break;
        TReal32 room = iGl->H() - 260;
        iMoved = ETrue;
        v->iScroll.iPos = Lim(iDownAt + (p.iY - iDownPt.iY) * v->iScroll.iMax / Max((TReal32)60, room), 0, v->iScroll.iMax);
        break;
        }
    case GSeek: SeekTo(p.iX); break;
    case GGlass: VolTo(p); break;
    default: break;
        }
    }

void CGpuUi::Drop(const TPoint& p, TInt64 aNow)
    {
    TInt grab = iGrab, act = iHot.iAct, arg = iHot.iArg;
    iGrab = GNone;
    TReal32 vx, vy;
    Velocity(aNow, vx, vy);
    switch (grab)
        {
    case GFlow:
        {
        CPageView& v = *iFlow;
        iFlow = NULL;
        v.iFVel = -vx / KStep;
        v.iFTarget = (TReal32)(TInt)(Lim(v.iFPos + v.iFVel * 0.25f, 0, v.iFMax) + 0.5f);
        return;
        }
    case GPage: if (iVS) { iVS->iHeld = EFalse; iVS->iVel = -vy; } iVS = NULL; return;
    case GSide: if (iHS) { iHS->iHeld = EFalse; iHS->iVel = -vx; } iHS = NULL; return;
    case GPivot:
        {
        // one header further at most, also with a quick flick
        TReal32 v = -vx / iGl->W(), to = iPv + v * 0.22f, at = iPvTo;
        iPvVel = v;
        PivotTo(to > at + 0.5f ? at + 1 : (to < at - 0.5f ? at - 1 : at));
        return;
        }
    case GKey: KeyUp(); return;
    case GList: iList.iHeld = EFalse; iList.iVel = -vy; return;
    case GMenu: iMenuScroll.iHeld = EFalse; iMenuScroll.iVel = -vy; return;
    case GSheet:
        iPVel = -vy / iGl->H();
        iPTo = Abs(vy) > 350 ? (vy < 0 ? 1 : 0) : (iP > 0.5f ? 1 : 0);
        SetTick();
        return;
    case GSeek:
        SeekTo(p.iX);
        iSeekT = aNow + 2500000;
        M().Command(ECmdSeekMs, NULL, iSeekMs);
        return;
    case GGlass: VolTo(p); iGlassT = aNow; return;
    case GDead: case GFast: return;
    default: break;
        }
    if (iHeld || iMoved) return;
    Do(act, arg);
    }

// a held video opens its menu
void CGpuUi::Hold(TInt aAct, TInt aArg)
    {
    CPageView* v = TopView();
    switch (aAct)
        {
    case APRow:
        iDown = EFalse;
        if (v && v->iPage) v->iPage->GpuAct(EGaMenu, aArg >> 6, aArg & 63);
        break;
    case AFlow:
        iDown = EFalse;
        if (v && v->iPage) v->iPage->GpuAct(EGaMenu, aArg >> 6, (TInt)(v->iFTarget + 0.5f));
        break;
    case AWRow: iDown = EFalse; Do(AWMenu, aArg); break;
    case ABar: case AVideo: iDown = EFalse; Do(AMore, 0); break;
    default: iHeld = EFalse; iDownT = NowUs(); break;       // not for this one: it stays a tap
        }
    }

void CGpuUi::Do(TInt aAct, TInt aArg)
    {
    CPageView* top = TopView();
    MGpuPage* page = top ? top->iPage : NULL;
    const RPointerArray<CUiItem>* q = NULL;
    switch (aAct)
        {
    case AFlow: if (page) FlowTap(*top, aArg >> 6); break;
    case ASearch: iHost.GpuDo(EGpuSearch, 0, NULL); break;
    case AAppMenu: iHost.GpuDo(EGpuAppMenu, 0, NULL); break;
    case ABar: iPTo = 1; iSw = 0; SetTick(); break;
    case AStop: iHost.GpuCloseWatch(); break;
    case AToggle: iCtlOn = ETrue; M().Command(ECmdToggle, NULL, 0); break;
    case ANext: M().Command(ECmdNext, NULL, 0); break;
    case APrev: M().Command(ECmdPrev, NULL, 0); break;
    case AMore: M().Command(ECmdPlayerMenu, iNow.iItem, 0); break;
    case AVideo: VideoTap(); break;
    case AFull: iForce = 1; Turn(); break;
    case AFullExit: iForce = iSens ? 0 : -1; Turn(); break;
    case AQuality: iHost.GpuDo(EGpuWatchBtn, EWBQuality, NULL); break;
    case ASheetDown: ClosePlayer(); SetTick(); break;
    case AWBtn: iHost.GpuDo(EGpuWatchBtn, aArg, NULL); break;
    case ATab:
        iTab = aArg;
        iLinesW = 0;
        if (aArg == TComments && iNow.iInfo && iNow.iInfo->iCommentsState != ELoadOk) iHost.GpuDo(EGpuWatchBtn, EWBComments, NULL);
        break;
    case AWRow:
        if (iNow.iInfo) iHost.GpuDo(EGpuWatchOpen, aArg, NULL);
        else M().Command(ECmdJump, NULL, aArg);
        break;
    case AWMenu:
        if (!iNow.iInfo) M().Command(ECmdQueueMenu, NULL, aArg);
        else if ((q = iNow.iInfo->iNext) != NULL && aArg < q->Count()) M().Command(ECmdItemMenu, (*q)[aArg], 0);
        break;
    case AKbOut: HideKeys(); break;
    case AKbClear: iKbText.Zero(); Typed(); break;
    case APBack: HideKeys(); iHost.GpuDo(EGpuBack, 0, NULL); break;
    case APivot: PivotTo(aArg); break;
    case APRow:
        HideKeys();
        if (!page) break;
            {
            TGpuRow r;
            page->GpuRow(aArg >> 6, r);
            if (r.iKind == EGrChips) { top->iScroll.Reset(); top->iFPos = top->iFTarget = 1; }     // other videos
            }
        page->GpuAct(EGaRow, aArg >> 6, aArg & 63);
        break;
    case ADlStop:
        if (page)
            {
            TGpuRow r;
            page->GpuRow(aArg >> 6, r);
            if (r.iItem) M().CancelDownload(*r.iItem);
            }
        break;
    case APBulk: if (page) page->GpuAct(EGaBulk, aArg, 0); break;
    case APSelAll: if (page) page->GpuAct(EGaSelAll, 0, 0); break;
    case APShuffle: if (page) page->GpuAct(EGaShuffle, 0, 0); break;
    case APSort: if (page) page->GpuAct(EGaSort, 0, 0); break;
    case APQuery: if (page) page->GpuAct(EGaQuery, 0, 0); break;
    case AMenuOut: iHost.GpuSheetDone(-1); break;
    case AMenuRow: iHost.GpuSheetDone(aArg); break;
    default: break;
        }
    Kick();
    }

// ------------------------------------------------------------------ turning
void CGpuUi::StartSensorL()
    {
    CSensrvChannelFinder* f = CSensrvChannelFinder::NewLC();
    RSensrvChannelInfoList list;
    CleanupClosePushL(list);
    TSensrvChannelInfo want;
    want.iChannelType = KSensrvChannelTypeIdOrientationData;
    f->FindChannelsL(list, want);
    if (!list.Count()) User::Leave(KErrNotFound);
    iSensor = CSensrvChannel::NewL(list[0]);
    iSensor->OpenChannelL();
    iSensor->StartDataListeningL(this, 1, 1, 0);
    CleanupStack::PopAndDestroy(2);
    }

void CGpuUi::DataReceived(CSensrvChannel& aChannel, TInt aCount, TInt)
    {
    TInt turn = iSens;
    for (TInt i = 0; i < aCount; i++)
        {
        TSensrvOrientationData d;
        TPckg<TSensrvOrientationData> p(d);
        if (aChannel.GetData(p) != KErrNone) break;
        // lying flat says nothing about how it is held: the screen stays as it is
        if (d.iDeviceOrientation == TSensrvOrientationData::EOrientationDisplayUp) turn = 0;
        else if (d.iDeviceOrientation == TSensrvOrientationData::EOrientationDisplayRightUp) turn = 1;
        else if (d.iDeviceOrientation == TSensrvOrientationData::EOrientationDisplayLeftUp) turn = 2;
        }
    if (turn == iSens) return;
    iSens = turn;
    iForce = -1;
    Turn();
    }

void CGpuUi::Turn()
    {
    TInt to = iForce >= 0 ? iForce : iSens;
    if (to == iWantTurn) return;
    iWantTurn = to;
    LetGo();
    Kick();
    }


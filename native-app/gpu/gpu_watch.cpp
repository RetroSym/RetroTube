// gpu_watch: the parts of CGpuUi (gpu_ui.h) about what plays: the watch sheet, the small player it
// shrinks to, the turned full screen, and where the video's own window goes.
#include "gpu_ui.h"
#include "gpu_log.h"
#include "ui_gfx.h"

const TInt KSkipUs = 800000;                // how long further taps add up
const TReal32 KMiniW = 100;                 // the picture of the small player
_LIT(KPlus, "+");
_LIT(KMinus, "-");
_LIT(KDot, " \x00B7 ");

TInt CGpuUi::PosMs()
    {
    if (iGrab == GSeek) return iSeekMs;
    if (iSeekT)
        {
        // after a seek the player needs a moment: no jump back to the old place
        if (NowUs() > iSeekT || (!iSkipDue && Abs(iNow.iPosMs - iSeekMs) < 1500)) iSeekT = 0;
        else return iSeekMs;
        }
    return iNow.iPosMs;
    }

TBool CGpuUi::Moving() const { return iNow.iItem && iNow.iVideo && (iNow.iState == EUiPlaying || iNow.iState == EUiPaused); }

// ------------------------------------------------------------------ the video's window
// layout pixels to a place on the screen, turned with the phone
TRect CGpuUi::OnScreen(TReal32 x, TReal32 y, TReal32 w, TReal32 h) const
    {
    TInt pw = Size().iWidth, ph = Size().iHeight;
    if (iGl->Turn() == 1) return TRect(TPoint((TInt)(pw - y - h), (TInt)x), TSize((TInt)h, (TInt)w));
    if (iGl->Turn() == 2) return TRect(TPoint((TInt)y, (TInt)(ph - x - w)), TSize((TInt)h, (TInt)w));
    return TRect(TPoint((TInt)x, (TInt)y + (iReal ? 0 : iTop)), TSize((TInt)w, (TInt)h));
    }

// it lies behind this one: Picture() leaves a hole where it stands still. While the sheet moves the
// still picture is drawn, the moving one comes back where it lands
void CGpuUi::PlaceVideo()
    {
    TRect r;
    if (Moving() && iTurn == iWantTurn && WantReal() == iReal && iGrab != GSheet)
        {
        TReal32 w = iGl->W();
        if (iP >= 1) r = OnScreen(0, 0, w, Land() ? (TReal32)iGl->H() : w * 9 / 16);
        else if (iP <= 0 && iPTo <= 0 && iBar >= 1 && iKb <= 0 && !iGl->Turn()) r = OnScreen(0, iGl->H() - KMiniH, KMiniW, KMiniH);
        }
    if (r == iVideo) return;
    iVideo = r;
    iHost.GpuPlaceVideo(r, iGl->Turn());
    Window().SetOrdinalPosition(0);
    }

void CGpuUi::Picture(TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aAlpha, TBool aSmall)
    {
    if (!iVideo.IsEmpty()) { iGl->Cut(x, y, w, h); return; }
    Art(ItemCover(iNow.iItem, ETrue), x, y, w, h, 0, aAlpha, aSmall);
    }

// ------------------------------------------------------------------ the sheet
// one picture on its way between the small player (iP 0) and the top of the sheet (1)
void CGpuUi::DrawWatch()
    {
    if (!iNow.iItem || iBar <= 0) return;
    const CUiItem& it = *iNow.iItem;
    TReal32 w = iGl->W(), h = iGl->H(), p = Clamp01(iP), bar = h - KMiniH * iBar;
    CCover* c = ItemCover(&it, ETrue);
    TUint32 tint = c && c->iTex ? c->iTint : 0x2C1B1A;
    TBool grow = iSw > 0;
    TReal32 fh = w * 9 / 16, oy = Mix(bar, 0, p);
    if (Land() && p >= 1)
        {
        iGl->Rect(iGl->White(), 0, 0, w, h, 0, 0, 1, 0, 0.01f);
        Picture(0, 0, w, h, 1, EFalse);
        Hot(AVideo, 0, 0, 0, w, h);
        DrawControls(0, w, h);
        return;
        }
    // the picture's box
    TReal32 x = 0, y = oy, pw = Mix(KMiniW, w, p), ph = Mix(KMiniH, fh, p), r = 0;
    if (grow) { x = Mix(iSx, 0, p); y = Mix(iSy, 0, p); pw = Mix(iSw, w, p); ph = Mix(iSh, fh, p); r = 10 * (1 - p); }
    if (p > 0) Hot(ADead, 0, 0, 0, w, h);
    if (grow) { Wash(tint, p); }
    else
        {
        if (p > 0) iGl->Rect(iGl->White(), 0, 0, w, oy, 0, 0, 0.55f * p, 0, 0.01f);
        iGl->Rect(iGl->White(), 0, oy, w, h - oy, 0x241A1B, 0x241A1B, Mix(0.95f, 1, p), 0, 0.01f);
        if (p > 0)
            {
            iGl->Rect(iGl->White(), 0, oy, w, h * 0.7f, tint, KPageBg, p, 0, 0.01f);
            iGl->Rect(iGl->White(), 0, oy + h * 0.7f, w, h * 0.3f, KPageBg, KPageBg, p, 0, 0.01f);
            }
        }
    if (p > 0.3f) DrawBody(y + ph, Clamp01((p - 0.3f) / 0.7f));
    if (iVideo.IsEmpty()) Art(c, x, y, pw, ph, r, 1, pw < 150);
    else iGl->Cut(x, y, pw, ph);
    if (p >= 1)
        {
        Hot(AVideo, 0, 0, 0, w, fh);
        DrawControls(0, w, fh);
        return;
        }
    if (grow) return;
    // the small player's words, gone as soon as it rises
    TReal32 a = Clamp01(1 - p * 5);
    if (a <= 0) return;
    DrawSeek(oy + 1, 0, w, 0, a);
    if (p <= 0) Hot(ABar, 0, 0, oy, w, KMiniH);
    if (Pressed(ABar, 0)) iGl->Rect(iGl->White(), KMiniW, oy + 2, w - KMiniW, KMiniH - 2, KWhite, KWhite, 0.07f * iPress, 0, 0.01f);
    TPtrC sub(it.iArtist->Length() ? *it.iArtist : *it.iSub);
    TInt st = iNow.iState;
    if (st == EUiError) sub.Set(_L("Cannot play"));
    else if (st == EUiLoading) sub.Set(_L("Loading..."));
    TReal32 room = w - KMiniW - 12 - 92;
    iText->Draw(EFSub, *it.iTitle, KMiniW + 12, oy + 20, KWhite, a, room);
    iText->Draw(EFTiny, sub, KMiniW + 12, oy + 39, st == EUiError ? KUiErr : KGrey, a, room);
    Btn(st == EUiPlaying || st == EUiLoading ? EIcPause : EIcPlay, 24, w - 68, oy + 29, KWhite, a, AToggle, 21, 27);
    Btn(EIcClose, 18, w - 24, oy + 29, KWhite, 0.8f * a, AStop, 23, 27);
    }

void CGpuUi::DrawSeek(TReal32 aY, TReal32 aX1, TReal32 aX2, TReal32 aGrow, TReal32 aAlpha)
    {
    TReal32 w = aX2 - aX1, h = 3 + 3 * aGrow, len = Max(1, iNow.iLenMs);
    iGl->Rect(iGl->White(), aX1, aY - h / 2, w, h, KWhite, KWhite, 0.28f * aAlpha, 0, 0.6f);
    if (iNow.iAvailMs > 0) iGl->Rect(iGl->White(), aX1, aY - h / 2, w * Clamp01(iNow.iAvailMs / len), h, KWhite, KWhite, 0.25f * aAlpha, 0, 0.6f);
    iGl->Rect(iGl->White(), aX1, aY - h / 2, w * Clamp01(PosMs() / len), h, KRed, KRed, aAlpha, 0, 0.6f);
    }

// over the picture: the seek line always, the rest for a few seconds after a tap
void CGpuUi::DrawControls(TReal32 oy, TReal32 w, TReal32 h)
    {
    TBool land = Land();
    TReal32 a = iCtl;
    TInt st = iNow.iState, len = iNow.iLenMs;
    DrawSkip(0, oy, w, h);
    if (a > 0)
        {
        iGl->Rect(iGl->White(), 0, oy, w, h, 0, 0, 0.32f * a, 0, 0.01f);
        iGl->Rect(iGl->White(), 0, oy, w, 56, 0, 0, 0.35f * a, 0, 0.01f);
        }
    TReal32 cx = w / 2, cy = oy + h / 2, gap = land ? 104 : 84;
    if (iNow.iMsg.Length() && st != EUiPlaying)
        Lines(EFSub, iNow.iMsg, cx, cy + 46, w - 60, 2, 18, st == EUiError ? KUiErr : KWhite, 0.95f, CGpuText::ECentre);
    if (st == EUiLoading)
        {
        // three dots, one after another
        TInt ph = (TInt)(NowUs() / 200000 % 3);
        for (TInt k = -1; k <= 1; k++) iGl->Rect(iGl->White(), cx + k * 16 - 5, cy - 5, 10, 10, KWhite, KWhite, k + 1 == ph ? 1 : 0.45f, 5);
        }
    TReal32 x1 = land ? 20 : 0, x2 = land ? w - 20 : w, sy = land ? oy + h - 30 : oy + h - 2;
    TReal32 line = land ? a : 1;
    if (line > 0 && len > 0)
        {
        DrawSeek(sy, x1, x2, iSeekGrow, line);
        TReal32 r = (6 + 3 * iSeekGrow) * Max(a, iSeekGrow), at = x1 + (x2 - x1) * Clamp01((TReal32)PosMs() / len);
        if (r > 1) iGl->Rect(iGl->White(), Lim(at, r, w - r) - r, sy - r, 2 * r, 2 * r, KRed, KRed, line, r, 1.4f);
        }
    if (a <= 0) return;
    iHotOn = a > 0.5f && iCtlOn;
    Btn(land ? EIcBack : EIcDown, 24, 26, oy + 28, KWhite, a, land ? AFullExit : ASheetDown, 26, 28);
    TReal32 right = w - 12;
    if (iNow.iVideo)
        {
        TBuf<12> q;
        if (iNow.iQuality) q.Format(_L("%dp"), iNow.iQuality);
        else q = _L("Quality");
        TReal32 qw = iText->Width(EFSub, q) + 24;
        right -= qw;
        iGl->Rect(iGl->White(), right, oy + 13, qw, 30, KWhite, KWhite, (Pressed(AQuality, 0) ? 0.35f : 0.2f) * a, 15, 1.4f);
        iText->Draw(EFSub, q, right + qw / 2, oy + 28, KWhite, a, 0, CGpuText::ECentre);
        Hot(AQuality, 0, right - 8, oy, qw + 20, 54);
        }
    if (land) iText->Draw(EFRowB, *iNow.iItem->iTitle, 56, oy + 28, KWhite, a, right - 72);
    Btn(EIcPrev, 26, cx - gap, cy, KWhite, a, APrev, 38, 36);
    Btn(EIcNext, 26, cx + gap, cy, KWhite, a, ANext, 38, 36);
    if (st != EUiLoading) Btn(st == EUiPlaying ? EIcPause : EIcPlay, 44, cx, cy, KWhite, a, AToggle, 42, 40);
    TBuf<40> t;
    GpuTime(PosMs(), t);
    t.Append(_L(" / "));
    GpuTime(len, t);
    TReal32 by = land ? sy - 26 : oy + h - 26;
    if (len > 0) iText->Draw(EFTiny, t, x1 + (land ? 0 : 14), by, KWhite, a);
    Btn(land ? EIcFullExit : EIcFull, 20, x2 - (land ? 8 : 24), by - 2, KWhite, a, land ? AFullExit : AFull, 26, 22);
    if (len > 0) Hot(ASeek, 0, x1, sy - (land ? 16 : 12), x2 - x1, land ? 46 : 28);
    iSeekX1 = x1; iSeekX2 = x2;
    iHotOn = ETrue;
    }

// the comments, or the text about the video, as lines that fit
void CGpuUi::BuildLines(TReal32 aW)
    {
    iLines.Reset();
    iLinesW = aW;
    iLinesGen = iText->Gen();
    iLinesTab = iTab;
    const CUiWatchInfo* in = iNow.iInfo;
    if (!in) return;
    TInt n = iTab == TAbout ? 1 : (in->iCommentList ? in->iCommentList->Count() : 0);
    for (TInt i = 0; i < n; i++)
        {
        TLine l;
        l.iHead = 1;
        if (iTab == TComments) { l.iText.Set(*(*in->iCommentList)[i]->iSub); iLines.Append(l); }
        l.iHead = 0;
        TPtrC t(iTab == TAbout ? (in->iDesc ? TPtrC(*in->iDesc) : TPtrC()) : TPtrC(*(*in->iCommentList)[i]->iTitle));
        while (t.Length())
            {
            // to the end of its own line first, then as much as fits
            TInt e = 0;
            while (e < t.Length() && t[e] != '\n' && t[e] != 0x2028 && t[e] != 0x2029) e++;
            TPtrC one(t.Left(e));
            do  {
                TInt cut = one.Length() ? iText->Break(EFSub, one, aW) : 0;
                l.iText.Set(one.Left(cut));
                if (iLines.Append(l) != KErrNone) return;
                one.Set(one.Mid(cut));
                }
            while (one.Length());
            t.Set(e < t.Length() ? t.Mid(e + 1) : TPtrC());
            }
        }
    }

// what is under the picture; all of it scrolls
void CGpuUi::DrawBody(TReal32 aTop, TReal32 aAlpha)
    {
    const CUiItem& it = *iNow.iItem;
    const CUiWatchInfo* in = iNow.iInfo;
    TReal32 w = iGl->W(), h = iGl->H(), vh = h - aTop, a = aAlpha, x = 16, y0 = aTop - iList.iPos, y = y0 + 24;
    if (vh <= 0) return;
    TBool hot = iHotOn;
    iHotOn = hot && a > 0.9f;
    Hot(AList, 0, 0, aTop, w, vh);
    iGl->Clip(0, aTop, w, vh);
    y += 23 * Lines(EFTitle, *it.iTitle, x, y, w - 32, 2, 23, KWhite, a);
    TBuf<120> t;
    if (in && in->iViews) t.Append(in->iViews->Left(40));
    if (in && in->iAge && in->iAge->Length()) { if (t.Length()) t.Append(KDot); t.Append(in->iAge->Left(40)); }
    if (!t.Length() && !in) t.Copy(it.iSub->Left(100));
    iText->Draw(EFTiny, t, x, y - 2, 0xCFC6C4, a, w - 32);
    y += 16;
    // the channel
    TReal32 bx = w - x;
    TPtrC chan(in && in->iChannel && in->iChannel->Length() ? TPtrC(*in->iChannel) : TPtrC(*it.iArtist));
    const HBufC8* face = in && in->iAvatar && in->iAvatar->Length() ? in->iAvatar : it.iAvatar;
    if (in && in->iSubscribed >= 0 && in->iSignedIn)
        {
        TPtrC s(in->iSubscribed ? _L("Subscribed") : _L("Subscribe"));
        TReal32 bw = iText->Width(EFSub, s) + 28;
        bx -= bw;
        Chip(s, bx, y + 8, bw, !in->iSubscribed, a, AWBtn, EWBSubscribe);
        }
    if (chan.Length())
        {
        Hot(AWBtn, EWBChannel, 0, y, bx - 8, 48);
        Art(face ? iCovers->Get(*face, ETrue) : NULL, x, y + 4, 40, 40, 20, a, ETrue);
        TReal32 pa = Pressed(AWBtn, EWBChannel) ? a * (1 - 0.4f * iPress) : a;
        TBool subs = in && in->iSubs && in->iSubs->Length();
        iText->Draw(EFRowB, chan, x + 52, y + (subs ? 16 : 24), KWhite, pa, bx - x - 62);
        if (subs) iText->Draw(EFTiny, *in->iSubs, x + 52, y + 35, KGrey, pa, bx - x - 62);
        y += 58;
        }
    // what to do with it
        {
        TBool sound = !iNow.iVideo;
        TInt like = in ? in->iLike : 0;
        TPtrC words[4] = { in && in->iLikes && in->iLikes->Length() ? TPtrC(*in->iLikes) : TPtrC(_L("Like")), TPtrC(_L("Save")),
                           sound ? TPtrC(_L("Watch")) : TPtrC(_L("Sound only")), TPtrC(_L("More")) };
        const TInt icon[4] = { like > 0 ? EIcThumbUpOn : EIcThumbUp, EIcPlus, sound ? EIcVideo : EIcVolHi, EIcMore };
        const TInt act[4] = { EWBLike, EWBSave, EWBListen, -1 };
        TReal32 cw = (w - 16) / 4;
        for (TInt i = 0; i < 4; i++)
            {
            TReal32 cx = 8 + cw * (i + 0.5f);
            TInt ac = act[i] < 0 ? AMore : AWBtn, arg = Max(0, act[i]);
            TReal32 pa = Pressed(ac, arg) ? a * (1 - 0.4f * iPress) : a;
            iText->Icon(icon[i], 22, cx, y + 16, i == 0 && like > 0 ? KOn : KWhite, pa);
            iText->Draw(EFTiny, words[i], cx, y + 40, 0xCFC6C4, pa, cw - 6, CGpuText::ECentre);
            Hot(ac, arg, cx - cw / 2, y - 4, cw, 58);
            }
        y += 60;
        }
    // up next, comments, about
    TReal32 cx = x;
    TInt tabs = in ? 3 : 1;
    if (!in) iTab = TNext;
    for (TInt i = 0; i < tabs; i++)
        {
        TPtrC s(i == TNext ? _L("Up next") : (i == TComments ? _L("Comments") : _L("About")));
        TReal32 cw = iText->Width(EFSub, s) + 28;
        Chip(s, cx, y + 4, cw, i == iTab, a, ATab, i);
        cx += cw + 8;
        }
    y += 46;
    if (iTab == TNext)
        {
        const RPointerArray<CUiItem>* q = in ? in->iNext : NULL;
        if (!in) M().Queue(q);
        TInt n = q ? q->Count() : 0;
        if (!n && in && in->iNextLoading) { DrawSkeleton(0, w, y, h, a); y += 300; }
        else if (!n) { iText->Draw(EFSub, _L("Nothing up next"), w / 2, y + 30, KGrey, a, 0, CGpuText::ECentre); y += 60; }
        TBool want = iWantCovers;
        iWantCovers = Abs(iList.iVel) < 1400;           // pictures of rows that only fly past are not loaded
        TGpuRow r;
        r.iKind = EGrItem;
        for (TInt i = 0; i < n; i++)
            {
            r.iItem = (*q)[i];
            TReal32 rh = RowH(r);
            if (y + rh > aTop && y < h)
                {
                DrawItemRow(*r.iItem, -1, 0, y, w, AWRow, i, a);
                TReal32 hy = Max(y, aTop);
                Hot(AWRow, i, 0, hy, w, y + rh - hy);
                }
            y += rh;
            }
        iWantCovers = want;
        }
    else
        {
        if (iLinesW != w - 32 || iLinesTab != iTab || (iLinesGen != iText->Gen() && !iText->Missing())) BuildLines(w - 32);
        TPtrC say;
        if (iTab == TComments)
            {
            if (in->iCommentsState == ELoadBusy) say.Set(_L("Loading..."));
            else if (in->iCommentsMsg && in->iCommentsMsg->Length() && !iLines.Count()) say.Set(*in->iCommentsMsg);
            else if (!iLines.Count()) say.Set(_L("No comments"));
            }
        else if (!iLines.Count()) say.Set(in->iLoaded ? _L("No description") : _L("Loading..."));
        if (say.Length()) y += 19 * Lines(EFSub, say, w / 2, y + 28, w - 40, 3, 19, KGrey, a, CGpuText::ECentre) + 30;
        for (TInt i = 0; i < iLines.Count(); i++)
            {
            const TLine& l = iLines[i];
            if (l.iHead) y += 12;
            if (y > aTop - 20 && y < h) iText->Draw(l.iHead ? EFTiny : EFSub, l.iText, x, y + 10, l.iHead ? KGrey : 0xF4F0EF, a, w - 32);
            y += 19;
            }
        }
    iGl->NoClip();
    iHotOn = hot;
    if (iP >= 1)
        {
        iList.iMax = Max((TReal32)0, y - y0 + 14 - vh);
        if (!iList.iHeld && iList.iPos > iList.iMax + vh) iList.iPos = iList.iMax;
        }
    }

// ------------------------------------------------------------------ taps on the picture
// ten seconds back or on: a round light on that side while the taps go on
void CGpuUi::DrawSkip(TReal32 x, TReal32 y, TReal32 w, TReal32 h)
    {
    if (iSkipA <= 0) return;
    TReal32 cx = x + w * (iTapSide < 0 ? 0.17f : 0.83f), d = h * 1.7f, edge = iTapSide < 0 ? x + w * 0.36f - d : x + w * 0.64f;
    iGl->Clip(x, y, w, h);
    iGl->Rect(iGl->White(), edge, y + h / 2 - d / 2, d, d, KWhite, KWhite, 0.2f * iSkipA, d / 2, 1.4f);
    iGl->NoClip();
    iText->Icon(iTapSide < 0 ? EIcRew : EIcFf, 28, cx, y + h / 2 - 14, KWhite, iSkipA);
    TBuf<24> t;
    t.Format(_L("%S%d seconds"), iTapSide < 0 ? &KMinus() : &KPlus(), iSkip);
    iText->Draw(EFSub, t, cx, y + h / 2 + 14, KWhite, iSkipA, w * 0.34f, CGpuText::ECentre);
    }

// two quick ones on a side jump 10 s, each further one 10 more; one shows or hides the controls
void CGpuUi::VideoTap()
    {
    TInt64 now = NowUs();
    TReal32 w = iGl->W();
    TInt side = iDownPt.iX < w * 0.36f ? -1 : (iDownPt.iX > w * 0.64f ? 1 : 0), dur = iNow.iLenMs;
    TBool on = now - iSkipT < KSkipUs;
    if (side && dur > 0 && side == iTapSide && (now - iTapT < 400000 || on))
        {
        iSeekMs = Max(0, Min(PosMs() + side * 10000, dur - 1000));
        iSeekT = now + 3000000;
        iSkip = on ? iSkip + 10 : 10;
        iSkipT = now;
        iSkipDue = ETrue;
        iCtlOn = EFalse;
        }
    else
        {
        iCtlOn = !iCtlOn;
        iTapSide = side;
        iSkipT = 0;
        }
    iTapT = now;
    SetTick();
    }

TBool CGpuUi::StepVideo(TInt64 aNow, TReal32 aDt)
    {
    TBool moving = EFalse;
    if (iForce > 0 && (!iNow.iItem || iPTo <= 0)) { iForce = -1; Turn(); }      // it is over: as the phone is held
    if (iSkipDue && aNow - iSkipT > 350000)
        {
        iSkipDue = EFalse;
        iSeekT = aNow + 2500000;
        if (iNow.iItem) M().Command(ECmdSeekMs, NULL, iSeekMs);
        }
    if (iCtlOn && !iDown && iNow.iState == EUiPlaying && aNow - iCtlT > 3500000) iCtlOn = EFalse;
    if (Ease(iCtl, iCtlOn ? 1 : 0, 12, aDt)) moving = ETrue;
    TBool skip = aNow - iSkipT < KSkipUs;
    if (Ease(iSkipA, skip ? 1 : 0, 14, aDt) || skip || iSkipDue) moving = ETrue;
    TBool glass = iGrab == GGlass || (iGlassT && aNow - iGlassT < 1100000);
    if (Ease(iGlass, glass ? 1 : 0, glass ? 20 : 9, aDt)) moving = ETrue;
    else if (!glass) iGlassT = 0;
    SetTick();
    return moving;
    }

// the volume keys: a see-through slider at the right edge that goes by itself
void CGpuUi::DrawGlass()
    {
    if (iGlass <= 0) return;
    const TReal32 KW = 46;
    TReal32 a = iGlass, h = Min((TReal32)230, iGl->H() - 110.0f), x = iGl->W() - 14 - KW + (1 - a) * 16, y = Land() ? (iGl->H() - h) / 2 : 100, v = Clamp01(iVolShow);
    iGlY = y; iGlH = h;
    iGl->Rect(iGl->White(), x - 1, y - 1, KW + 2, h + 2, KWhite, KWhite, 0.3f * a, KW / 2 + 1, 1.4f);
    iGl->Rect(iGl->White(), x, y, KW, h, 0x50505A, 0x2A2A32, 0.5f * a, KW / 2, 1.4f);
    if (v > 0)
        {
        iGl->Clip(x, y + h * (1 - v), KW, h * v + 1);
        iGl->Rect(iGl->White(), x, y, KW, h, KWhite, KWhite, 0.78f * a, KW / 2, 1.4f);
        iGl->NoClip();
        }
    iText->Icon(v > 0.5f ? EIcVolHi : EIcVolLo, 20, x + KW / 2, y + h - 25, v > 0.12f ? 0x2A2A2E : KWhite, a);
    if (a > 0.5f) Hot(AGlass, 0, x - 10, y - 8, KW + 24, h + 16);
    }

// a touch on the picture's window belongs to what is drawn over it
void CGpuUi::Pointer(const TPointerEvent& aEvent)
    {
    TPointerEvent e(aEvent);
    e.iPosition -= PositionRelativeToScreen();
    TRAP_IGNORE(HandlePointerEventL(e));
    }

// gpu_pages: the parts of CGpuUi (gpu_ui.h) that show pages: the start screen's big headers, the
// video flow, the app's pages as rows, and how they slide.
#include <e32math.h>
#include "gpu_ui.h"
#include "gpu_log.h"
#include "ui_gfx.h"

const TReal32 KTop = 98;                    // rows start here under a big title and its line
const TReal32 KHomeTop = 62;                // and here under the big headers
const TReal32 KSelH = 56;                   // the bar with what to do with the chosen videos
const TReal32 KCard = 200, KCardH = 112, KCardGap = 12, KSideX = 16;
const TInt KCards = 20;
const TReal32 KPicW = 146, KPicH = 82;      // a row's picture
const TReal32 KFlowW = 288, KFlowH = 162;   // the video in the middle of the flow
const TReal32 KFace = 58, KFaceStep = 74;   // round channel pictures

TReal32 CGpuUi::RowH(const TGpuRow& r) const
    {
    switch (r.iKind)
        {
        case EGrFlow: return KFlowH + 118;
        case EGrFaces: return 96;
        case EGrTitle: return 46;
        case EGrStrap: return 20;
        case EGrText: return 70;
        case EGrError: return 124;
        case EGrItem: return r.iItem && r.iItem->iKind == EKindArtist ? 72 : KPicH + 14;
        case EGrCards: return KCardH + 68;
        case EGrChips: return 46;
        case EGrLib: return 60;
        case EGrMoods: return 52;
        case EGrRecent: return 46;
        case EGrMore: return 60;
        case EGrSet: return 54;
        default: return KPicH + 14;
        }
    }

static TInt Mod(TInt a, TInt n) { return n > 0 ? ((a % n) + n) % n : 0; }
static TInt Floor(TReal32 v) { TInt i = (TInt)v; return i > v ? i - 1 : i; }

static TUint32 MixRgb(TUint32 a, TUint32 b, TReal32 t)
    {
    TUint32 c = 0;
    for (TInt s = 0; s <= 16; s += 8) c |= (TUint32)Mix((TReal32)((a >> s) & 255), (TReal32)((b >> s) & 255), t) << s;
    return c;
    }

// how many different channels the videos have, and where the aN-th one is
static TInt Faces(const RPointerArray<CUiItem>& aList, TInt aN)
    {
    TInt n = 0;
    for (TInt i = 0; i < aList.Count() && i < 60; i++)
        {
        if (!aList[i]->iAvatar || !aList[i]->iAvatar->Length()) continue;
        TBool had = EFalse;
        for (TInt k = 0; k < i && !had; k++) had = aList[k]->iAvatar && *aList[k]->iAvatar == *aList[i]->iAvatar;
        if (had) continue;
        if (n++ == aN) return i;
        }
    return aN < 0 ? n : -1;
    }

// ------------------------------------------------------------------ a page's rows
// heights again when the page made other rows; the place in it stays
void CGpuUi::Measure(CPageView& v)
    {
    if (!v.iPage) { v.iGen = -1; v.iY.Reset(); return; }
    TInt gen = v.iPage->GpuGen();
    if (gen == v.iGen && v.iY.Count()) return;
    if (v.iSideRow >= 0) { v.iSide[v.iSideRow] = v.iSideS.iPos; v.iSideRow = -1; v.iSideS.iVel = 0; }
    v.iGen = gen;
    v.iY.Reset();
    TInt n = v.iPage->GpuRows();
    TReal32 y = 0;
    TGpuRow r;
    v.iY.Append(0);
    for (TInt i = 0; i < n; i++)
        {
        v.iPage->GpuRow(i, r);
        y += RowH(r);
        if (v.iY.Append(y) != KErrNone) break;
        }
    while (v.iSide.Count() < n && v.iSide.Append(0) == KErrNone) {}
    }

TReal32 CGpuUi::SideMax(const TGpuRow& r, CPageView& v)
    {
    TReal32 w = iGl->W(), all = 0;
    if (r.iKind == EGrCards) all = KSideX * 2 + Min(KCards, r.iList->Count()) * (KCard + KCardGap) - KCardGap;
    else if (r.iKind == EGrFaces) all = KSideX * 2 + Faces(*r.iList, -1) * KFaceStep - (KFaceStep - KFace);
    else if (r.iKind == EGrChips)
        {
        TInt on, n = v.iPage->GpuChips(on);
        all = KSideX * 2 - 8;
        for (TInt i = 0; i < n; i++) all += iText->Width(EFSub, v.iPage->GpuChip(i)) + 36;
        }
    return Max((TReal32)0, all - w);
    }

void CGpuUi::Chip(const TDesC& aText, TReal32 x, TReal32 y, TReal32 w, TBool aOn, TReal32 aAlpha, TInt aAct, TInt aArg)
    {
    if (x > iGl->W() || x + w < 0) return;
    TReal32 a = aAlpha * (Pressed(aAct, aArg) ? 1 - 0.3f * iPress : 1);
    iGl->Rect(iGl->White(), x, y, w, 32, KWhite, KWhite, aOn ? a : 0.13f * a, 16, 1.4f);
    iText->Draw(EFSub, aText, x + w / 2, y + 16, aOn ? KInk : KWhite, aAlpha, w - 12, CGpuText::ECentre);
    if (aAlpha > 0.5f) Hot(aAct, aArg, x - 4, y - 6, w + 8, 44);
    }

// a picture by its address: "ico:N" is a coloured tile, else from the web
void CGpuUi::ArtId(const TDesC8& aId, TUint32 aColor, TReal32 x, TReal32 y, TReal32 w, TReal32 h, TReal32 aR, TReal32 aAlpha, TBool aSmall, TBool aWant)
    {
    if (aId.Length() == 5 && aId.Left(4).Compare(_L8("ico:")) == 0)
        {
        static const TInt KGlyph[] = { EIcVideo, EIcPerson, EIcLibrary, EIcQueue, EIcShuffle, EIcDl, EIcPlus };
        TInt g = aId[4] - '0';
        if (g < 0 || g > 6) g = 0;
        TUint32 c = aColor ? aColor : 0x5A2A26;
        iGl->Rect(iGl->White(), x, y, w, h, c, c, aAlpha, aR, 1.4f);
        iText->Icon(KGlyph[g], h > 100 ? 64 : 22, x + w / 2, y + h / 2, KWhite, 0.92f * aAlpha);
        return;
        }
    CCover* c = aId.Length() ? iCovers->Get(aId, aWant) : NULL;
    if (c && c->iState == CCover::EFailed) c = NULL;
    Art(c, x, y, w, h, aR, aAlpha, aSmall);
    }

// ------------------------------------------------------------------ the flow
// one face of the flow as a quad whose left and right edges have their own depth
void CGpuUi::Face(const CCover* aC, const TReal32* aX, const TReal32* aSc, TReal32 aCy, TReal32 aLight, TReal32 aAlpha)
    {
    TReal32 fade = aC && aC->iTex ? aC->iFade : 0;
    for (TInt pass = fade >= 1 ? 1 : 0; pass < 2; pass++)
        {
        // pass 0: the plain card under a picture that is still fading in
        if (pass == 1 && fade <= 0) break;
        TReal32 lum = (pass ? fade : 0.19f) * aLight * aAlpha, al = (pass ? fade : 1) * aAlpha;
        iGl->Crop(1, 1, 0, 0);
        TGlVtx v[4];
        for (TInt i = 0; i < 4; i++)
            {
            TInt rx = i & 1, by = i >> 1;
            v[i].x = aX[rx];
            v[i].y = aCy + (by ? KFlowH / 2 : -KFlowH / 2) * aSc[rx];
            v[i].w = 1 / aSc[rx];
            v[i].u = rx; v[i].v = by;
            v[i].r = v[i].g = v[i].b = lum;
            v[i].a = al;
            }
        iGl->Quad(pass ? aC->iTex : iGl->White(), v, KFlowW, KFlowH, 10, 1.4f);
        }
    }

// a video aD places from the middle: those beside it turn 48 degrees and step back into the dark
void CGpuUi::FlowCard(const CUiItem& it, TReal32 aD, TReal32 aCy, TReal32 aShow, TBool aPressed)
    {
    TReal32 t = Lim(aD, -1, 1), at = Abs(t), xc = t * 236 + (aD - t) * 96, zc = at * 90;
    TReal sn, cs;
    Math::Sin(sn, t * 0.838);
    Math::Cos(cs, t * 0.838);
    TReal32 x[2], sc[2], k = aPressed && at < 0.5f ? 1 - 0.03f * iPress : 1;
    for (TInt i = 0; i < 2; i++)
        {
        TReal32 u = (i ? KFlowW : -KFlowW) / 2;
        sc[i] = 1200 * k / (1200 + zc - u * (TReal32)sn);
        x[i] = iGl->W() / 2 + (xc + u * (TReal32)cs) * sc[i];
        }
    if (x[1] + iGl->Shift() < -4 || x[0] + iGl->Shift() > iGl->W() + 4) return;
    TReal32 dark = Max((TReal32)0.3f, 1 - 0.4f * at - Max((TReal32)0, Abs(aD) - 1) * 0.12f);
    if (at < 0.5f) iGl->Shadow(x[0], aCy - KFlowH / 2 + 8, x[1] - x[0], KFlowH, 24, 0.55f * aShow * (1 - 2 * at));
    Face(ItemCover(&it, EFalse), x, sc, aCy, dark, aShow);
    Badge(it, x[1] - 8, aCy + KFlowH / 2 - 8, aShow * Clamp01(1 - 3 * at));
    }

void CGpuUi::DrawFlow(CPageView& v, const TGpuRow& r, TReal32 y, TInt aRow, TReal32 aShow)
    {
    const RPointerArray<CUiItem>& l = *r.iList;
    TInt n = Min((TInt)KFlowN, l.Count());
    if (!n) return;
    v.iFMax = n - 1;
    if (v.iFTarget > v.iFMax) v.iFTarget = v.iFMax;
    if (v.iFPos > v.iFMax + 1) v.iFPos = v.iFMax;
    TReal32 w = iGl->W(), cy = y + 10 + KFlowH / 2;
    TInt mid = Max(0, Min(n - 1, Floor(v.iFPos + 0.5f)));
    // the pictures: the middle first, then its neighbours
    if (iWantCovers) for (TInt d = 0; d <= 3; d++)
        {
        if (mid + d < n) ItemCover(l[mid + d], ETrue);
        if (d && mid - d >= 0) ItemCover(l[mid - d], ETrue);
        }
    Hot(AFlow, aRow << 6, 0, y, w, KFlowH + 96);
    TBool press = Pressed(AFlow, aRow << 6);
    // back to front
    for (TInt d = 4; d >= 0; d--)
        for (TInt s = -1; s <= 1; s += 2)
            {
            TInt i = mid + d * s;
            if ((d == 0 && s > 0) || i < 0 || i >= n) continue;
            FlowCard(*l[i], i - v.iFPos, cy, aShow, press);
            }
    if (press) { iZoomX = (w - KFlowW) / 2; iZoomY = cy - KFlowH / 2; iZoomW = KFlowW; iZoomH = KFlowH; }
    const CUiItem& it = *l[mid];
    TReal32 a = aShow * Clamp01(1 - Abs(v.iFPos - mid) * 2.4f), ty = cy + KFlowH / 2 + 28, tw = Min(w - 40, (TReal32)460);
    TInt k = Lines(EFTitle, *it.iTitle, w / 2, ty, tw, 2, 23, KWhite, a, CGpuText::ECentre);
    iText->Draw(EFSub, it.iSub->Length() ? *it.iSub : *it.iArtist, w / 2, ty + k * 23 + 1, 0xCFC6C4, a, tw, CGpuText::ECentre);
    }

// a tap: the middle one plays, one beside it comes to the middle
void CGpuUi::FlowTap(CPageView& v, TInt aRow)
    {
    TInt mid = Floor(v.iFPos + 0.5f);
    TReal32 dx = iDownPt.iX - iGl->W() / 2;
    if (Abs(v.iFPos - v.iFTarget) > 0.3f) { v.iFTarget = Lim(mid, 0, v.iFMax); return; }
    if (Abs(dx) > KFlowW / 2) v.iFTarget = Lim(mid + (dx > 0 ? 1 : -1), 0, v.iFMax);
    else v.iPage->GpuAct(EGaRow, aRow, Max(0, mid));
    }

// the colour of the video in the middle; without a flow, of the first picture
TUint32 CGpuUi::PageTint(CPageView& v)
    {
    const TUint32 KNone = 0x2C1B1A;
    TGpuRow r;
    for (TInt i = 0; v.iPage && i < 3 && i < v.iPage->GpuRows(); i++)
        {
        v.iPage->GpuRow(i, r);
        if (r.iKind != EGrFlow || !r.iList->Count()) continue;
        TInt n = Min((TInt)KFlowN, r.iList->Count());
        TReal32 at = Lim(v.iFPos, 0, n - 1);
        TUint32 c[2];
        for (TInt k = 0; k < 2; k++)
            {
            const CCover* p = ItemCover((*r.iList)[Min(n - 1, (TInt)at + k)], EFalse);
            c[k] = p && p->iTex ? MixRgb(KNone, p->iTint, p->iFade) : KNone;
            }
        return MixRgb(c[0], c[1], at - (TInt)at);
        }
    return KNone;
    }

// ------------------------------------------------------------------ rows
void CGpuUi::DrawItemRow(const CUiItem& it, TInt aSel, TReal32 x, TReal32 y, TReal32 w, TInt aAct, TInt aArg, TReal32 aShow)
    {
    TBool on = iNow.iItem && it.IsTrack() && *iNow.iItem->iId == *it.iId, chan = it.iKind == EKindArtist, p = Pressed(aAct, aArg);
    TReal32 ph = chan ? 56 : KPicH, pw = chan ? 56 : KPicW, px = x + 14, py = y + 7, k = p ? 1 - 0.04f * iPress : 1;
    if (p) iGl->Rect(iGl->White(), x + 6, y + 1, w - 12, ph + 12, KWhite, KWhite, 0.07f * iPress * aShow, 10);
    ArtId(*it.iThumb, it.iColor, px + pw * (1 - k) / 2, py + ph * (1 - k) / 2, pw * k, ph * k, chan ? 28 * k : 8, aShow, ETrue, iWantCovers);
    if (p) { iZoomX = px + iGl->Shift(); iZoomY = py; iZoomW = pw; iZoomH = ph; }
    if (!chan) Badge(it, px + pw - 5, py + ph - 5, aShow);
    TReal32 tx = px + pw + 12, right = x + w - 14;
    if (aSel >= 0)
        {
        TReal32 cx = right - 10, cy = py + ph / 2;
        iGl->Rect(iGl->White(), cx - 11, cy - 11, 22, 22, KWhite, KWhite, (aSel ? 1 : 0.4f) * aShow, 11, 1.4f);
        if (!aSel) iGl->Rect(iGl->White(), cx - 9, cy - 9, 18, 18, KPageBg, KPageBg, aShow, 9, 1.4f);
        else iGl->Rect(iGl->White(), cx - 4, cy - 4, 8, 8, KRed, KRed, aShow, 4, 1.4f);
        right -= 30;
        }
    TReal32 room = right - tx;
    TPtrC sub(it.iSub->Length() ? *it.iSub : *it.iArtist);
    if (chan)
        {
        iText->Draw(EFRowB, *it.iTitle, tx, y + 26, KWhite, aShow, room);
        iText->Draw(EFTiny, sub, tx, y + 47, KGrey, aShow, room);
        return;
        }
    TInt n = Lines(EFSub, *it.iTitle, tx, y + 18, room, 2, 19, on ? KOn : 0xF4F0EF, aShow);
    TReal32 sy = y + 18 + n * 19 + 1;
    TBuf<32> dt;
    TInt dp = it.IsTrack() ? M().DownloadProgress(it, dt) : -1;
    if (dp >= 0)
        {
        room -= 34;                             // the cross that stops it
        iText->Draw(EFTiny, dt, tx, sy, KOn, aShow, room);
        iGl->Rect(iGl->White(), tx, sy + 9, room, 4, KWhite, KWhite, 0.18f * aShow, 2);
        if (dp > 0) iGl->Rect(iGl->White(), tx, sy + 9, Max((TReal32)4, room * dp / 1000), 4, KRed, KRed, aShow, 2);
        return;
        }
    TInt m = it.IsTrack() ? M().DownloadMark(it) : 0;
    if (m) { iText->Icon(EIcDl, 14, tx + 7, sy, m == 2 ? KOn : KGrey, aShow); tx += 20; room -= 20; }
    // the channel on its own line where the words allow it
    TReal32 full = iText->Width(EFTiny, sub);
    if (full <= room || it.iArtist->Length() == 0 || sub.Find(*it.iArtist) != 0 || sub.Length() <= it.iArtist->Length() + 3) Lines(EFTiny, sub, tx, sy, room, 2, 16, KGrey, aShow);
    else
        {
        iText->Draw(EFTiny, *it.iArtist, tx, sy, KGrey, aShow, room);
        iText->Draw(EFTiny, sub.Mid(it.iArtist->Length() + 3), tx, sy + 16, KGrey, aShow, room);
        }
    }

void CGpuUi::DrawFaces(const TGpuRow& r, TReal32 x, TReal32 y, TInt aRow, TReal32 aShow)
    {
    for (TInt k = 0; k < 60; k++)
        {
        TReal32 cx = x + KSideX + k * KFaceStep;
        if (cx > iGl->W()) break;
        TInt i = Faces(*r.iList, k);
        if (i < 0 || i > 63) break;             // 6 bits of the touch argument
        if (cx + KFaceStep < 0) continue;
        const CUiItem& it = *(*r.iList)[i];
        TInt arg = (aRow << 6) | i;
        TReal32 s = KFace * (Pressed(APRow, arg) ? 1 - 0.06f * iPress : 1), d = (KFace - s) / 2;
        Art(iCovers->Get(*it.iAvatar, iWantCovers), cx + d, y + 6 + d, s, s, s / 2, aShow, ETrue);
        iText->Draw(EFTiny, *it.iArtist, cx + KFace / 2, y + 78, 0xCFC6C4, aShow, KFaceStep - 6, CGpuText::ECentre);
        Hot(APRow, arg, cx - 6, y, KFaceStep, 94);
        }
    }

void CGpuUi::DrawCards(const TGpuRow& r, TReal32 x, TReal32 y, TInt aRow, TReal32 aShow)
    {
    TInt n = Min(KCards, r.iList->Count());
    for (TInt i = 0; i < n; i++)
        {
        TReal32 cx = x + KSideX + i * (KCard + KCardGap);
        if (cx + KCard < 0) continue;
        if (cx > iGl->W()) break;
        const CUiItem& it = *(*r.iList)[i];
        TInt arg = (aRow << 6) | i;
        TBool p = Pressed(APRow, arg);
        TReal32 k = p ? 1 - 0.04f * iPress : 1, w = KCard * k, h = KCardH * k;
        ArtId(*it.iThumb, it.iColor, cx + (KCard - w) / 2, y + 4 + (KCardH - h) / 2, w, h, 9, aShow, EFalse, iWantCovers);
        if (p) { iZoomX = cx + iGl->Shift(); iZoomY = y + 4; iZoomW = KCard; iZoomH = KCardH; }
        Badge(it, cx + KCard - 6, y + KCardH - 2, aShow);
        iText->Draw(EFSub, *it.iTitle, cx, y + KCardH + 19, 0xF4F0EF, aShow, KCard);
        iText->Draw(EFTiny, it.iSub->Length() ? *it.iSub : *it.iArtist, cx, y + KCardH + 38, KGrey, aShow, KCard);
        Hot(APRow, arg, cx, y, KCard + KCardGap, KCardH + 60);
        }
    }

// the rows between aTop and aBottom; y0: where the first one is
void CGpuUi::DrawRows(CPageView& v, TInt /*aFlags*/, TReal32 x, TReal32 w, TReal32 y0, TReal32 aTop, TReal32 aBottom, TReal32 aShow)
    {
    if (!v.iPage || v.iY.Count() < 1) { DrawSkeleton(x, w, y0, aBottom, aShow); return; }
    TInt n = v.iY.Count() - 1, lo = 0, hi = n;
    while (lo < hi) { TInt m = (lo + hi) / 2; if (y0 + v.iY[m + 1] <= aTop) lo = m + 1; else hi = m; }
    TGpuRow r;
    for (TInt i = lo; i < n; i++)
        {
        TReal32 y = y0 + v.iY[i], h = v.iY[i + 1] - v.iY[i];
        if (y >= aBottom) break;
        v.iPage->GpuRow(i, r);
        TInt arg = i << 6;
        TReal32 hy = Max(y, aTop), hh = Min(y + h, aBottom) - hy;
        TBool p = Pressed(APRow, arg);
        switch (r.iKind)
            {
        case EGrFlow: DrawFlow(v, r, y, i, aShow); break;
        case EGrTitle:
            iText->Draw(EFRowB, r.iText, x + 18, y + 27, KWhite, aShow, w - (r.iMore ? 110 : 36));
            if (r.iMore)
                {
                iText->Draw(EFSub, _L("See all"), x + w - 18, y + 27, KOn, aShow, 0, CGpuText::ERight);
                Hot(APRow, arg, x + w - 100, hy, 100, hh);
                }
            break;
        case EGrStrap: iText->Draw(EFTiny, r.iText, x + 18, y + 12, KGrey, aShow, w - 36); break;
        case EGrText: case EGrError:
            {
            TPtrC t(r.iText);
            TReal32 ty = y + 20;
            for (TInt k = 0; k < 3 && t.Length(); k++, ty += 19)
                {
                TInt c = iText->Break(EFSub, t, w - 40);
                iText->Draw(EFSub, t.Left(c), x + 20, ty, r.iKind == EGrError ? KUiErr : KGrey, aShow, w - 36);
                t.Set(t.Mid(c));
                }
            if (r.iKind == EGrError) Chip(_L("Try again"), x + 18, y + 80, 104, EFalse, aShow, APRow, arg);
            break;
            }
        case EGrItem:
            if (!r.iItem) break;
            DrawItemRow(*r.iItem, r.iSel, x, y, w, APRow, arg, aShow);
            Hot(APRow, arg, x, hy, w, hh);
            if (r.iSel < 0 && r.iItem->IsTrack())
                {
                TBuf<32> dt;
                if (M().DownloadProgress(*r.iItem, dt) >= 0)
                    {
                    iText->Icon(EIcClose, 16, x + w - 28, y + 60, KWhite, (Pressed(ADlStop, arg) ? 0.5f : 0.85f) * aShow);
                    Hot(ADlStop, arg, x + w - 54, y + 36, 54, 48);
                    }
                }
            break;
        case EGrCards: case EGrChips: case EGrFaces:
            {
            TReal32 side = v.iSideRow == i ? v.iSideS.iPos : v.iSide[i], sx = x - side;
            Hot(APStrip, arg, x, hy, w, hh);
            if (r.iKind == EGrFaces) { DrawFaces(r, sx, y, i, aShow); break; }
            if (r.iKind == EGrCards) { DrawCards(r, sx, y, i, aShow); break; }
            TInt on = -1, c = v.iPage->GpuChips(on);
            sx += KSideX;
            for (TInt k = 0; k < c && k < 64; k++)
                {
                TReal32 cw = iText->Width(EFSub, v.iPage->GpuChip(k)) + 28;
                Chip(v.iPage->GpuChip(k), sx, y + 7, cw, k == on, aShow, APRow, arg | k);
                sx += cw + 8;
                }
            break;
            }
        case EGrSet:
            {
            if (p) iGl->Rect(iGl->White(), x + 6, y, w - 12, h - 1, KWhite, KWhite, 0.09f * iPress * aShow, 6);
            TReal32 vw = iText->Width(EFRow, r.iText2);
            if (r.iText2.Length() > 22 || vw + iText->Width(EFRow, r.iText) > w - 60)
                {
                iText->Draw(EFRow, r.iText, x + 18, y + 18, 0xF2F2F2, aShow, w - 36);
                iText->Draw(EFTiny, r.iText2, x + 18, y + 38, KGrey, aShow, w - 36);
                }
            else
                {
                iText->Draw(EFRow, r.iText, x + 18, y + 27, 0xF2F2F2, aShow, w - 36);
                iText->Draw(EFRow, r.iText2, x + w - 18, y + 27, 0xCFC6C4, aShow, 0, CGpuText::ERight);
                }
            Hot(APRow, arg, x, hy, w, hh);
            break;
            }
        case EGrLib:
            if (p) iGl->Rect(iGl->White(), x + 6, y, w - 12, h - 1, KWhite, KWhite, 0.09f * iPress * aShow, 6);
            iGl->Rect(iGl->White(), x + 16, y + 8, 42, 42, KWhite, KWhite, 0.1f * aShow, 21, 1.4f);
            iText->Icon(r.iIcon, 22, x + 37, y + 29, KWhite, aShow);
            iText->Draw(EFRow, r.iText, x + 70, y + (r.iText2.Length() ? 20 : 29), 0xF2F2F2, aShow, w - 88);
            iText->Draw(EFTiny, r.iText2, x + 70, y + 40, KGrey, aShow, w - 88);
            Hot(APRow, arg, x, hy, w, hh);
            break;
        case EGrMoods:
            {
            TReal32 cw = (w - 42) / 2;
            for (TInt k = 0; k < 2; k++)
                {
                const CUiItem* m = k ? r.iItem2 : r.iItem;
                if (!m) continue;
                TReal32 mx = x + 16 + k * (cw + 10);
                TUint32 mc = m->iColor ? m->iColor : KOn;
                iGl->Rect(iGl->White(), mx, y + 4, cw, 44, KWhite, KWhite, 0.1f * aShow * (Pressed(APRow, arg | k) ? 1 - 0.3f * iPress : 1), 8, 1.4f);
                iGl->Rect(iGl->White(), mx, y + 12, 4, 28, mc, mc, aShow, 2, 1);
                iText->Draw(EFSub, *m->iTitle, mx + 16, y + 26, 0xF2F2F2, aShow, cw - 24);
                Hot(APRow, arg | k, mx, y, cw + 5, 52);
                }
            break;
            }
        case EGrRecent:
            if (p) iGl->Rect(iGl->White(), x + 6, y, w - 12, h - 1, KWhite, KWhite, 0.09f * iPress * aShow, 6);
            iText->Icon(EIcSearch, 18, x + 32, y + 23, KGrey, aShow);
            iText->Draw(EFRow, r.iText, x + 60, y + 23, 0xF2F2F2, aShow, w - 78);
            Hot(APRow, arg, x, hy, w, hh);
            break;
        case EGrMore:
            iText->Draw(EFSub, r.iMore ? _L("Loading...") : _L("Load more"), x + w / 2, y + 28, KGrey, aShow, 0, CGpuText::ECentre);
            Hot(APRow, arg, x, hy, w, hh);
            if (!r.iMore && iHotOn) iMoreRow = i;       // reached: the next part loads by itself (after the frame)
            break;
        default: DrawSkeleton(x, w, y, y + h, aShow); break;
            }
        }
    }

void CGpuUi::DrawSkeleton(TReal32 x, TReal32 w, TReal32 y, TReal32 aBottom, TReal32 aShow)
    {
    for (TInt i = 0; y < aBottom - 1; y += KPicH + 14, i++)
        {
        TReal32 tx = x + 14 + KPicW + 12, tw = w - KPicW - 40;
        iGl->Rect(iGl->White(), x + 14, y + 7, KPicW, KPicH, KWhite, KWhite, 0.07f * aShow, 8, 1.4f);
        iGl->Rect(iGl->White(), tx, y + 14, tw - 20 * (i % 3), 11, KWhite, KWhite, 0.08f * aShow, 5, 1.4f);
        iGl->Rect(iGl->White(), tx, y + 33, tw * 0.6f, 11, KWhite, KWhite, 0.08f * aShow, 5, 1.4f);
        iGl->Rect(iGl->White(), tx, y + 54, tw * 0.45f, 8, KWhite, KWhite, 0.05f * aShow, 4, 1.4f);
        }
    }

// the end of the scrolling, once the rows are measured; aHead: what scrolls above them
void CGpuUi::Limit(CPageView& v, TReal32 aHead, TReal32 aRoom)
    {
    TReal32 all = v.iY.Count() ? v.iY[v.iY.Count() - 1] : 0;
    TReal32 mx = Max((TReal32)0, aHead + all + 12 - aRoom);
    TGpuRow r;
    // still loading: keep the place, the rows come back
    if (mx < v.iScroll.iMax && v.iPage && v.iPage->GpuRows())
        {
        v.iPage->GpuRow(v.iPage->GpuRows() - 1, r);
        if (r.iKind == EGrSkel) return;
        }
    else if (mx < v.iScroll.iMax && (!v.iPage || !v.iPage->GpuRows())) return;
    v.iScroll.iMax = mx;
    if (v.iScroll.iPos > mx + 300 && !v.iScroll.iHeld) { v.iScroll.iPos = mx; v.iScroll.iVel = 0; }
    }

// what lies below the rows: the small player, the chosen videos' bar
TReal32 CGpuUi::PageEnd(TInt aFlags) const
    {
    TReal32 keys = iKbLive ? KeysH() * iKb : 0;
    return iGl->H() - Max(keys, BarH()) - (aFlags & EGfSelect ? KSelH : 0);
    }

void CGpuUi::DrawFast(CPageView& v, TInt aFlags, TReal32 aTop, TReal32 aEnd)
    {
    // a long list: a bar to hold, with the letter of the name it is at
    TReal32 room = aEnd - aTop;
    if (v.iScroll.iMax < room * 4 || !iHotOn) return;
    TReal32 w = iGl->W(), a = iFast;
    if (a <= 0.01f) return;
    TReal32 y = aTop + 4 + Clamp01(v.iScroll.iPos / v.iScroll.iMax) * (room - 56);
    TBool held = iGrab == GFast;
    iGl->Rect(iGl->White(), w - (held ? 9 : 7), y, held ? 6 : 4, 48, held ? KOn : 0xB0B0B4, held ? KOn : 0xB0B0B4, a, 2);
    if (a > 0.4f) Hot(APFast, 0, w - 34, y - 16, 34, 80);
    if (!held || !(aFlags & EGfLetters)) return;
    TInt lo = 0, n = v.iY.Count() - 1;
    while (lo < n - 1 && v.iY[lo + 1] <= v.iScroll.iPos) lo++;
    TGpuRow r;
    v.iPage->GpuRow(lo, r);
    if (!r.iItem || !r.iItem->iTitle->Length()) return;
    TBuf<1> c(r.iItem->iTitle->Left(1));
    c.UpperCase();
    iGl->Rect(iGl->White(), w - 92, y - 6, 56, 56, 0x3A3A3E, 0x303034, 0.96f, 28, 1.4f);
    iText->Draw(EFHead, c, w - 64, y + 22, KOn, 1, 0, CGpuText::ECentre);
    }

// chosen videos: what to do with them
void CGpuUi::DrawSelectBar(TInt aFlags)
    {
    TReal32 w = iGl->W(), y = PageEnd(aFlags);
    iGl->Rect(iGl->White(), 0, y, w, KSelH, 0x3A2422, 0x2C1B1A, 1, 0, 0.01f);
    static const TInt KOp[] = { EBulkQueue, EBulkPlaylist, EBulkDownload };
    TInt n = aFlags & EGfNoDl ? 2 : 3;
    for (TInt i = 0; i < n; i++)
        {
        TPtrC t(i == 0 ? _L("+ Queue") : (i == 1 ? _L("+ Playlist") : _L("Download")));
        TReal32 cw = w / n;
        iText->Draw(EFRowB, t, cw * i + cw / 2, y + 27, KWhite, Pressed(APBulk, KOp[i]) ? 1 - 0.5f * iPress : 1, cw - 10, CGpuText::ECentre);
        Hot(APBulk, KOp[i], cw * i, y, cw, KSelH);
        }
    }

// ------------------------------------------------------------------ a page with a big title
void CGpuUi::DrawPlainPage(CPageView& v)
    {
    TReal32 w = iGl->W();
    TGpuHead h;
    h.iFlags = 0;
    v.iPage->GpuHead(h);
    Wash(PageTint(v), 1);
    TReal32 top = h.iLine.Length() || (h.iFlags & (EGfQuery | EGfSort)) ? KTop : 68, end = PageEnd(h.iFlags);
    Measure(v);
    Limit(v, 0, end - top);
    Hot(APage, 0, 0, top, w, end - top);
    iGl->Clip(0, top, w, end - top);
    DrawRows(v, h.iFlags, 0, w, top - v.iScroll.iPos, top, end, 1);
    iGl->NoClip();
    DrawFast(v, h.iFlags, top, end);
    Btn(EIcBack, 22, 24, 37, KWhite, 1, APBack);
    TBool sel = h.iFlags & EGfSelect;
    TReal32 right = sel ? 80 : (h.iFlags & EGfShuffle ? 56 : 20);
    iText->Draw(EFHead, h.iTitle, 50, 37, KWhite, 1, w - 50 - right);
    if (sel)
        {
        iText->Draw(EFRow, _L("All"), w - 20, 38, KOn, 1, 0, CGpuText::ERight);
        Hot(APSelAll, 0, w - 70, 14, 70, 46);
        DrawSelectBar(h.iFlags);
        }
    else if (h.iFlags & EGfShuffle) Btn(EIcShuffle, 22, w - 26, 37, KWhite, 1, APShuffle);
    DrawLine(h, 0, w - 24);
    }

// the line under the title: how many and in which order, or what is searched for
void CGpuUi::DrawLine(const TGpuHead& h, TReal32 x, TReal32 aRoom, TReal32 aY)
    {
    if (h.iFlags & EGfQuery)
        {
        TReal32 w = iGl->W();
        iGl->Rect(iGl->White(), 14, 60, w - 28, 34, KWhite, KWhite, Pressed(APQuery, 0) ? 0.2f : 0.13f, 17, 1.4f);
        iText->Icon(EIcSearch, 18, 32, 78, KGrey, 1);
        TBool on = iKbTo > 0 && iKbLive;
        DrawTyped(on ? TPtrC(iKbText) : h.iLine, _L("Search YouTube"), 50, 78, w - 96, on);
        Hot(APQuery, 0, 0, 58, w, 40);
        if (on && iKbText.Length()) Btn(EIcClose, 16, w - 30, 78, KGrey, 1, AKbClear, 22, 20);
        return;
        }
    if (!h.iLine.Length()) return;
    TBool sort = (h.iFlags & EGfSort) && !(h.iFlags & EGfSelect);
    TReal32 a = Pressed(APSort, 0) ? 1 - 0.5f * iPress : 1;
    iText->Draw(EFSub, h.iLine, x + 18, aY, sort ? 0xC4C4C8 : KGrey, a, aRoom - 24);
    if (!sort) return;
    TReal32 tw = Min(iText->Width(EFSub, h.iLine), aRoom - 24);
    iText->Icon(EIcDown, 16, x + 30 + tw, aY + 1, KGrey, a);
    Hot(APSort, 0, x, aY - 18, Min(aRoom, tw + 60), 36);
    }

// ------------------------------------------------------------------ a page with a big picture: a playlist or a channel
void CGpuUi::DrawHeadPage(CPageView& v, TReal32 aOpen)
    {
    TReal32 w = iGl->W(), hh = iGl->H(), dx = iGl->Shift();
    TBool land = Land(), zoom = v.iZw > 0;
    TGpuHead h;
    h.iFlags = 0;
    v.iPage->GpuHead(h);
    TBool round = h.iFlags & EGfRound;
    TReal32 show = zoom ? Clamp01(aOpen * 1.8f - 0.8f) : 1, dy = zoom ? 18 * (1 - aOpen) : 0;
    CCover* c = h.iCover.Length() && h.iCover.Left(4).Compare(_L8("ico:")) ? iCovers->Get(h.iCover, ETrue) : NULL;
    Wash(c && c->iTex ? c->iTint : 0x2C1B1A, zoom ? aOpen : 1);
    Measure(v);
    TReal32 end = PageEnd(h.iFlags), up = v.iScroll.iPos * aOpen;
    // turned: the picture and the words stay at the left, the rows go by at the right
    TReal32 col = land ? 280 : w, rx = land ? 280 : 0, rw = w - rx;
    TReal32 pw = round ? 116 : (land ? 232 : KFlowW), ph = round ? 116 : pw * 9 / 16, x = (col - pw) / 2, y = 60 - (land ? 0 : up);
    Hot(APage, 0, 0, 0, w, end);
    TReal32 nx = col / 2, nw = col - 32, ny = y + ph + 28 + dy;
    ny += 23 * Lines(EFTitle, h.iTitle, nx, ny, nw, 2, 23, KWhite, show, CGpuText::ECentre);
    if (h.iLine.Length())
        {
        iText->Draw(EFSub, h.iLine, nx, ny, 0xCFC6C4, Pressed(APSort, 0) ? show * (1 - 0.4f * iPress) : show, nw, CGpuText::ECentre);
        if ((h.iFlags & EGfSort) && !(h.iFlags & EGfSelect)) Hot(APSort, 0, nx - 110, ny - 14, 220, 28);
        ny += 20;
        }
    TReal32 head = land ? 14 : ny - dy + up + 6;
    Limit(v, head, end);
    iGl->Clip(rx, 0, rw, end);
    DrawRows(v, h.iFlags, rx, rw, head + dy - up, 0, end, show);
    iGl->NoClip();
    if (!land) DrawFast(v, h.iFlags, 60, end);
    // the picture last: on its way from the row it was in, it lies over everything
    TReal32 r = round ? ph / 2 : 10;
    if (zoom && aOpen < 1)
        {
        x = Mix(v.iZx, x, aOpen) - dx; y = Mix(v.iZy, y, aOpen);
        pw = Mix(v.iZw, pw, aOpen); ph = Mix(v.iZh, ph, aOpen);
        r = round ? ph / 2 : Mix(8, 10, aOpen);
        }
    if (y + ph > 0)
        {
        if (!round) iGl->Shadow(x, y + 6, pw, ph, 22, 0.55f * aOpen);
        ArtId(h.iCover, 0, x, y, pw, ph, r, 1, pw < 150, ETrue);
        }
    if (up > ph + 30 && !land)
        {
        // the picture went by: the name stays, and the way back is readable
        iGl->Rect(iGl->White(), 0, 0, w, 56, KPageBg, KPageBg, 0.94f, 0, 0.01f);
        iText->Draw(EFRowB, h.iTitle, 50, 29, KWhite, 1, w - 110);
        }
    Btn(EIcBack, 22, 24, 29, KWhite, show, APBack);
    if (h.iFlags & EGfSelect)
        {
        iText->Draw(EFRow, _L("All"), land ? 268 : w - 20, 30, KWhite, 1, 0, CGpuText::ERight);
        Hot(APSelAll, 0, land ? 220 : w - 70, 6, 60, 46);
        DrawSelectBar(h.iFlags);
        }
    else if (h.iFlags & EGfShuffle) Btn(EIcShuffle, 22, land ? 256 : w - 26, 29, KWhite, show, APShuffle);
    }

// ------------------------------------------------------------------ the start screen: big headers side by side
CPageView* CGpuUi::PivotView(TInt aI)
    {
    if (aI < 0 || aI >= KPivotMax) return NULL;
    if (!iPvV[aI]) iPvV[aI] = new CPageView(NULL);
    CPageView* v = iPvV[aI];
    if (!v) return NULL;
    MGpuPage* p = iHost.GpuPivotPage(aI);
    if (p != v->iPage) { v->iPage = p; v->iGen = -1; }
    return v;
    }

void CGpuUi::DrawHome()
    {
    TReal32 w = iGl->W(), dx = iGl->Shift(), end = PageEnd(0);
    TInt n = iHost.GpuPivots(), base = Floor(iPv);
    TReal32 f = iPv - base;
    TBool hot = iHotOn;
    TInt at = Mod(Floor(iPvTo + 0.5f), n);
    CPageView* v[2] = { PivotView(Mod(base, n)), PivotView(Mod(base + 1, n)) };
    if (!v[0] || !v[1]) return;
    Wash(MixRgb(PageTint(*v[0]), PageTint(*v[1]), f), 1);
    for (TInt k = 0; k < 2; k++)
        {
        if (k && f < 0.0005f) break;
        iGl->SetShift(dx + (k - f) * w);
        iHotOn = hot && Mod(base + k, n) == at;
        Measure(*v[k]);
        Limit(*v[k], 0, end - KHomeTop);
        Hot(APage, 0, 0, KHomeTop, w, end - KHomeTop);
        iGl->Clip(0, KHomeTop, w, end - KHomeTop);
        DrawRows(*v[k], 0, 0, w, KHomeTop - v[k]->iScroll.iPos, KHomeTop, end, 1);
        iGl->NoClip();
        if (f < 0.0005f && v[k]->iPage) DrawFast(*v[k], 0, KHomeTop, end);
        }
    iGl->SetShift(dx);
    iHotOn = hot;
    Hot(APHead, 0, 0, 0, w, 60);
    TReal32 limit = w - 88, x = 18;
    TBuf<24> name;
    iHost.GpuPivotName(Mod(base, n), name);
    x -= f * (iText->Width(EFHead, name) + 22);
    iGl->Clip(0, 0, limit, 62);
    for (TInt k = 0; k < n && x < limit; k++)
        {
        iHost.GpuPivotName(Mod(base + k, n), name);
        TReal32 nw = iText->Width(EFHead, name), a = Mix(1, 0.32f, Clamp01(Abs(k - f)));
        a *= Clamp01((limit - x) / 50) * Clamp01((x + nw) / 30);
        iText->Draw(EFHead, name, x, 36, KWhite, a);
        if (k || f < 0.5f) Hot(APivot, base + k, Max(x - 8, 0), 8, Min(nw + 20, limit - x + 8), 50);
        x += nw + 22;
        }
    iGl->NoClip();
    Btn(EIcSearch, 22, w - 64, 37, KWhite, 1, ASearch, 21);
    Btn(EIcMore, 22, w - 22, 37, KWhite, 1, AAppMenu, 21);
    }

// ------------------------------------------------------------------ levels: 0 the start screen, then what lies over it
CPageView* CGpuUi::TopView()
    {
    if (iNavTo > iLev.Count()) return NULL;
    return iNavTo > 0 ? iLev[iNavTo - 1] : PivotView(Mod(Floor(iPvTo + 0.5f), iHost.GpuPivots()));
    }

void CGpuUi::DrawLevel(TInt aLevel, TReal32 aOpen)
    {
    if (aLevel == 0) { DrawHome(); return; }
    CPageView* v = iLev[aLevel - 1];
    TGpuHead h;
    h.iFlags = 0;
    v->iPage->GpuHead(h);
    if (h.iFlags & EGfHead) DrawHeadPage(*v, aOpen);
    else DrawPlainPage(*v);
    }

void CGpuUi::DrawLevels(TReal32)
    {
    TReal32 w = iGl->W();
    TInt lo = Min(Max(0, Floor(iNav + 0.0002f)), iLev.Count());
    TReal32 f = Clamp01(iNav - lo);
    if (lo >= iLev.Count() || f < 0.0004f) f = 0;
    CPageView* up = f > 0 ? iLev[lo] : NULL;
    TBool zoom = up && up->iZw > 0;
    iWantCovers = ETrue;
    CPageView* top = TopView();
    if (top && Abs(top->iScroll.iVel) > 1400) iWantCovers = EFalse;       // rows that only fly past
    if (iGrab == GFast) iWantCovers = EFalse;
    iHotOn = lo == iNavTo;
    iGl->SetShift(up && !zoom ? -0.25f * w * f : 0);
    DrawLevel(lo, 1);
    if (up)
        {
        iGl->SetShift(0);
        iHotOn = lo + 1 == iNavTo;
        if (!zoom) iGl->Rect(iGl->White(), 0, 0, w, iGl->H(), 0, 0, 0.55f * f, 0, 0.01f);
        iGl->SetShift(zoom ? 0 : w * (1 - f));
        DrawLevel(lo + 1, zoom ? f : 1);
        iGl->SetShift(0);
        }
    iHotOn = ETrue;
    }

void CGpuUi::Purge()
    {
    // what slid away goes for good
    while (iLev.Count() > iNavTo)
        {
        CPageView* v = iLev[iLev.Count() - 1];
        iLev.Remove(iLev.Count() - 1);
        MGpuPage* p = v->iPage;
        delete v;
        if (p) iHost.GpuGone(p);
        }
    }

void CGpuUi::AddLevel(CPageView* v, TBool aSlide)
    {
    if (!v) return;
    if (iKbLive) HideKeys();
    if (iNav > iNavTo) iNav = iNavTo;       // another page was still leaving
    Purge();
    if (iLev.Append(v) != KErrNone) { delete v; return; }
    iNavTo = iLev.Count();
    iNavVel = 0;
    if (!aSlide) iNav = iNavTo;
    LetGo();
    iZoomW = 0;
    iIdle = ETrue;
    Kick();
    }

void CGpuUi::Push(MGpuPage* aPage, TBool aSlide)
    {
    CPageView* v = new CPageView(aPage);
    if (v && aSlide && iZoomW > 0)
        {
        // the picture that was tapped grows into the new page's
        TGpuHead h;
        h.iFlags = 0;
        aPage->GpuHead(h);
        if ((h.iFlags & EGfHead) && h.iCover.Length()) { v->iZx = iZoomX; v->iZy = iZoomY; v->iZw = iZoomW; v->iZh = iZoomH; }
        }
    AddLevel(v, aSlide);
    }

void CGpuUi::Pop()
    {
    if (iNavTo <= 0) return;
    if (iKbLive) HideKeys();
    iNavTo--;
    LetGo();
    Kick();
    }

void CGpuUi::ShowPivot(TInt aPivot)
    {
    iPvTo = aPivot;
    if (iNavTo > 0) { iPv = iPvTo; iPvVel = 0; }
    iIdle = ETrue;
    Kick();
    }

void CGpuUi::PivotsChanged()
    {
    // other headers: stay on the same one, or go to the first
    TInt n = iHost.GpuPivots(), at = Mod(Floor(iPvTo + 0.5f), Max(1, iPvN));
    if (n != iPvN)
        {
        iPvN = n;
        iPv = iPvTo = at < n ? at : 0;
        iPvVel = 0;
        }
    iIdle = ETrue;
    Kick();
    }

// ------------------------------------------------------------------ small things of the pages
void CGpuUi::LetGo()
    {
    iDown = EFalse;
    iGrab = GNone;
    if (iVS) iVS->iHeld = EFalse;
    if (iHS) iHS->iHeld = EFalse;
    iVS = iHS = NULL;
    iFlow = NULL;
    iList.iHeld = iMenuScroll.iHeld = EFalse;
    }

TScroll* CGpuUi::PageScroll()
    {
    CPageView* v = TopView();
    return v ? &v->iScroll : NULL;
    }

void CGpuUi::PivotTo(TReal32 aTo)
    {
    iPvTo = aTo;
    TInt n = Max(1, iHost.GpuPivots());
    iHost.GpuPivotOn(Mod(Floor(aTo + 0.5f), n));
    }

// what glides by itself; ETrue: something moved
TBool CGpuUi::StepPages(TReal32 aDt)
    {
    TBool moving = EFalse;
    CPageView* v = TopView();
    TBool roll = EFalse;
    if (v)
        {
        roll = v->iScroll.Step(aDt);
        if (v->iSideS.Step(aDt)) moving = ETrue;
        if (iGrab != GFlow && Spring(v->iFPos, v->iFVel, v->iFTarget, 10, aDt, 0.0008f)) moving = ETrue;
        if (iNav == iNavTo && !iPvVel && iPv == iPvTo && iGrab != GPivot)
            {
            TInt n = Max(1, iHost.GpuPivots());         // went round: the same header, a small number again
            iPv = iPvTo = Mod(Floor(iPvTo + 0.5f), n);
            }
        }
    TReal32 to = roll || iGrab == GFast ? 1 : 0;
    if (iFast != to)
        {
        iFast += (to - iFast) * Min((TReal32)1, aDt * (to ? 10 : 3));
        if (Abs(iFast - to) < 0.02f) iFast = to;
        moving = ETrue;
        }
    return moving || roll;
    }


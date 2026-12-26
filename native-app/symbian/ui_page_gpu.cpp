// ui_page_gpu: a CUiPage as rows for the graphics-chip screens (MGpuPage, gpu_if.h). The page keeps
// building its blocks as before; what the chip's screens draw themselves (headers, sort pills) is left out.
#include <badesca.h>
#include "ui_page.h"
#include "ui_view.h"
#include "ui_log.h"

// the words for the order in the line under the title
static const TDesC& OrderText(TInt aSort, TBool aLiked)
    {
    _LIT(KNew, "newest first"); _LIT(KOld, "oldest first"); _LIT(KAz, "A to Z"); _LIT(KArtist, "by artist");
    _LIT(KAlbum, "by album"); _LIT(KTime, "by length");
    switch (aSort)
        {
        case ESortRecent: return aLiked ? KNew() : KNullDesC();
        case ESortOldest: return aLiked ? KOld() : KNullDesC();
        case ESortTitle: return KAz;
        case ESortArtist: return KArtist;
        case ESortAlbum: return KAlbum;
        default: return KTime;
        }
    }

static void CountText(TInt aN, const TDesC& aOne, const TDesC& aMany, TDes& aOut)
    {
    aOut.Num(aN);
    aOut.Append(' ');
    aOut.Append(aN == 1 ? aOne : aMany);
    }

// rows that are not one block: what they show starts at the block (code - base)
const TInt KMapLib = -1;                 // You: the chips
const TInt KMapFlow = 1000000, KMapFaces = 2000000;
const TInt KFlowItems = 12;              // the videos in the flow (CGpuUi::KFlowN), the others are rows

// after every build: which blocks are rows, and the line under the title
void CUiPage::GpuBuilt()
    {
    iGpuGen++;
    iGpuMap.Reset();
    iGpuFlags = 0;
    iGpuArtist.Set(KNullDesC);
    TInt flow = -1;                      // the first video of the feed: a cover flow starts there
    if (iType == EPageHome || iType == EPageExplore)
        for (TInt i = 0; i < iBlocks.Count() && flow < 0; i++)
            if (iBlocks[i].iKind == EBItem && iBlocks[i].iItem->IsTrack() && iBlocks[i].iList->Count() >= 3) flow = i;
    if (iType == EPageLibrary) iGpuMap.Append(KMapLib);
    for (TInt i = 0; i < iBlocks.Count(); i++)
        {
        const TUiBlock& b = iBlocks[i];
        TInt k = b.iKind;
        if (k == EBListHead || k == EBHeader || k == EBActions || k == EBGap || (k == EBChips && iSortChips)) continue;
        if (flow >= 0)
            {
            if (k == EBTitle && i + 1 == flow) continue;         // the big header says it
            if (i == flow)
                {
                TBool face = EFalse;
                for (TInt n = 0; n < b.iList->Count() && !face; n++) face = (*b.iList)[n]->iAvatar != NULL;
                if (face && iType == EPageExplore) iGpuMap.Append(KMapFaces + i);
                iGpuMap.Append(KMapFlow + i);
                }
            if (k == EBItem && b.iList == iBlocks[flow].iList && b.iIndex < KFlowItems) continue;
            }
        if (iGpuMap.Append(i) != KErrNone) break;
        }
    const RPointerArray<CUiItem>* t = Tracks();
    TInt n = t ? t->Count() : 0;
    if (iType == EPageSearch) iGpuFlags |= EGfQuery;
    if (iType == EPageDetail || (iType == EPageList && n)) iGpuFlags |= EGfHead;
    if (n && (iType == EPageDetail || iType == EPageList)) iGpuFlags |= EGfShuffle;
    if (iSortable && iSort >= ESortTitle && iSort <= ESortAlbum) iGpuFlags |= EGfLetters;
    if (iSortable) iGpuFlags |= EGfSort;
    if (iType == EPageDetail && iItem)
        {
        if (iItem->iKind == EKindArtist) iGpuFlags |= EGfRound;
        else iGpuArtist.Set(*iItem->iArtist);
        }
    GpuLine();
    iView.GpuRefresh();
    }

void CUiPage::GpuLine()
    {
    TBuf<100>& l = iGpuLine;
    l.Zero();
    const RPointerArray<CUiItem>* t = Tracks();
    TInt n = t ? t->Count() : 0;
    if (iType == EPageSearch) { l.Copy(Query().Left(l.MaxLength())); return; }
    if (iType == EPageSettings) { if (iSub) l.Copy(iSub->Left(l.MaxLength())); return; }
    if (iSelect)
        {
        l.Copy(_L("Tap videos to choose them"));
        return;
        }
    if (iType == EPageDetail)
        {
        if (iItem && iItem->iSub) l.Copy(iItem->iSub->Left(70));
        if (!l.Length() && n) CountText(n, _L("video"), _L("videos"), l);
        }
    else if (iType == EPageList && n)
        {
        CountText(n, _L("video"), _L("videos"), l);
        if (iGpuFlags & EGfHead)
            {
            TInt sum = 0;
            for (TInt i = 0; i < n && sum >= 0; i++) sum = (*t)[i]->iDurSecs > 0 ? sum + (*t)[i]->iDurSecs : -1;
            if (sum >= 5400) l.AppendFormat(_L(" \x00B7 %d h %d min"), sum / 3600, sum / 60 % 60);
            else if (sum > 0) l.AppendFormat(_L(" \x00B7 %d min"), Max(1, (sum + 30) / 60));
            }
        }
    if (iSortable)
        {
        const TDesC& o = OrderText(iSort, LikedPage());
        if (o.Length() && l.Length() + o.Length() + 4 < l.MaxLength()) { if (l.Length()) l.Append(_L(" \x00B7 ")); l.Append(o); }
        }
    }

void CUiPage::GpuHead(TGpuHead& aOut)
    {
    aOut.iFlags = iGpuFlags | (iSelect ? EGfSelect : 0);
    aOut.iTitle.Set(Title());
    if (iSelect)
        {
        iGpuSel.Format(_L("%d chosen"), iSelN);
        aOut.iTitle.Set(iGpuSel);
        }
    aOut.iArtist.Set(iGpuArtist);
    aOut.iLine.Set(iGpuLine);
    aOut.iCover.Set(KNullDesC8);
    if (iType == EPageDetail && iItem) aOut.iCover.Set(*iItem->iThumb);
    else if ((iGpuFlags & EGfHead) && iOwn.Count()) aOut.iCover.Set(*iOwn[0]->iThumb);
    }

TInt CUiPage::GpuRows() { return iBuilt ? iGpuMap.Count() : 5; }     // not made yet: grey ones

// the short value of a setting ("On" of "On: related songs after the queue"); a longer text stays whole
static TPtrC ValueOf(const TDesC& aText)
    {
    TInt c = aText.Locate(':'), b = aText.Find(_L(" (")), e = aText.Length();
    if (c > 0) e = Min(e, c);
    if (b > 0) e = Min(e, b);
    return e <= 22 ? aText.Left(e) : TPtrC(aText);
    }

void CUiPage::GpuRow(TInt aRow, TGpuRow& aOut)
    {
    Mem::FillZ(&aOut, sizeof(aOut));
    aOut.iText.Set(KNullDesC);
    aOut.iText2.Set(KNullDesC);
    aOut.iSel = -1;
    aOut.iKind = EGrSkel;
    if (aRow < 0 || aRow >= iGpuMap.Count()) return;
    TInt m = iGpuMap[aRow];
    if (m == KMapLib) { aOut.iKind = EGrChips; return; }
    if (m >= KMapFlow)
        {
        aOut.iKind = m >= KMapFaces ? EGrFaces : EGrFlow;
        aOut.iList = iBlocks[m % KMapFlow].iList;
        return;
        }
    const TUiBlock& b = iBlocks[m];
    aOut.iItem = b.iItem;
    aOut.iItem2 = b.iItem2;
    aOut.iList = b.iList;
    aOut.iIcon = b.iIcon;
    if (b.iText) aOut.iText.Set(*b.iText);
    if (b.iText2) aOut.iText2.Set(*b.iText2);
    switch (b.iKind)
        {
        case EBTitle: aOut.iKind = EGrTitle; aOut.iMore = b.iShelf != NULL; break;
        case EBStrap: aOut.iKind = EGrStrap; break;
        case EBText: aOut.iKind = EGrText; break;
        case EBError: aOut.iKind = EGrError; break;
        case EBItem:
            if (b.iItem->iKind == EKindText) { aOut.iKind = EGrText; aOut.iText.Set(*b.iItem->iTitle); break; }
            if (!b.iItem->iId->Length() && !b.iItem->IsTrack()) { aOut.iKind = EGrTitle; aOut.iText.Set(*b.iItem->iTitle); break; }
            aOut.iKind = EGrItem;
            if (iSelect && b.iAct == 1 && b.iArg < iSel.Count()) aOut.iSel = iSel[b.iArg];
            break;
        case EBRow: aOut.iKind = EGrCards; break;
        case EBChips: aOut.iKind = EGrChips; break;
        case EBLib:
            aOut.iKind = b.iAct == EActSetting ? EGrSet : EGrLib;
            if (aOut.iKind == EGrSet) aOut.iText2.Set(ValueOf(aOut.iText2));
            break;
        case EBMoods: aOut.iKind = EGrMoods; break;
        case EBRecent: aOut.iKind = EGrRecent; break;
        case EBMore: aOut.iKind = EGrMore; aOut.iMore = iFeed >= 0 && iView.Model().MoreBusy(iFeed); break;
        default: break;
        }
    }

TInt CUiPage::GpuChips(TInt& aOn)
    {
    aOn = iType == EPageLibrary ? -1 : ChipOn();
    return iType == EPageLibrary ? 3 : ChipCount();
    }

const TDesC& CUiPage::GpuChip(TInt aI)
    {
    if (iType != EPageLibrary) return ChipName(aI);
    _LIT(KHistory, "History"); _LIT(KDownloads, "Downloads"); _LIT(KLiked, "Liked");
    return aI == 0 ? KHistory() : aI == 1 ? KDownloads() : KLiked();
    }

// the line under a list's title: its order, and what can be done with the whole list
void CUiPage::GpuSortL()
    {
    CDesCArrayFlat* o = new (ELeave) CDesCArrayFlat(8);
    CleanupStack::PushL(o);
    for (TInt i = ESortRecent; i < ESortCount; i++) o->AppendL(SortName(i));
    o->AppendL(_L("Select videos"));
    o->AppendL(_L("Download all"));
    TInt k = iView.HostChoose(_L("Order"), *o);
    CleanupStack::PopAndDestroy(o);
    if (k < 0) return;
    if (k == ESortCount) { SetSelect(ETrue); return; }
    if (k > ESortCount) { BulkAction(KBulkAll); return; }
    TUiAction a;
    a.iType = EActSort;
    a.iArg = k;
    HandleAction(a);
    }

// a video's channel, by the id that came with the video
void CUiPage::GpuChannelL(const CUiItem& aItem)
    {
    if (!aItem.iParams || !aItem.iParams->Length()) { iView.Toast(_L("Open the video to see its channel")); return; }
    CUiItem* c = CUiItem::NewL(EKindArtist, NULL, NULL, NULL, NULL, NULL, NULL, 0);
    CleanupStack::PushL(c);
    HBufC8* id = aItem.iParams->AllocL();
    delete c->iId;
    c->iId = id;
    HBufC* t = aItem.iArtist->AllocL();
    delete c->iTitle;
    c->iTitle = t;
    if (aItem.iAvatar) { HBufC8* p = aItem.iAvatar->AllocL(); delete c->iThumb; c->iThumb = p; }
    iView.HostOpenL(EPageDetail, c);
    CleanupStack::PopAndDestroy(c);
    }

void CUiPage::GpuAct(TInt aAct, TInt aRow, TInt aSub)
    {
    TUiAction a;
    switch (aAct)
        {
    case EGaSort: TRAP_IGNORE(GpuSortL()); return;
    case EGaQuery: a.iType = EActQuery; iView.DoAction(a); return;
    case EGaShuffle: case EGaPlay: a.iType = EActPlayAll; a.iArg = aAct == EGaShuffle; HandleAction(a); return;
    case EGaSelAll: a.iType = EActSelect; a.iArg = 1; HandleAction(a); return;
    case EGaBulk: a.iType = EActBulk; a.iArg = aRow; HandleAction(a); return;
    default: break;
        }
    if (aRow < 0 || aRow >= iGpuMap.Count()) return;
    TInt m = iGpuMap[aRow];
    if (m == KMapLib)
        {
        static const TInt KArgs[] = { ELibYtHistory, ELibVideos, ELibYtSongs };
        if (aAct == EGaMenu || aSub < 0 || aSub > 2) return;
        a.iType = EActLib; a.iArg = KArgs[aSub];
        iView.DoAction(a);
        return;
        }
    const TUiBlock& b = iBlocks[m % KMapFlow];
    if (m >= KMapFlow)
        {
        if (aSub < 0 || aSub >= b.iList->Count()) return;
        const CUiItem* it = (*b.iList)[aSub];
        if (m >= KMapFaces) { if (aAct != EGaMenu) TRAP_IGNORE(GpuChannelL(*it)); return; }
        a.iType = aAct == EGaMenu ? EActItemMenu : EActOpen;
        a.iItem = it; a.iList = b.iList; a.iArg = aSub;
        iView.DoAction(a);
        return;
        }
    a.iArg = b.iArg;
    switch (b.iKind)
        {
        case EBTitle: if (!b.iShelf) return; a.iType = EActShelfMore; a.iShelf = b.iShelf; break;
        case EBError: a.iType = EActRetry; break;
        case EBItem:
            if (iSelect && b.iAct == 1) { if (aAct == EGaMenu) return; a.iType = EActSelRow; break; }
            a.iType = aAct == EGaMenu ? EActItemMenu : EActOpen;
            a.iItem = b.iItem; a.iList = b.iList; a.iArg = b.iIndex;
            break;
        case EBRow:
            if (aSub < 0 || aSub >= b.iList->Count()) return;
            a.iType = aAct == EGaMenu ? EActItemMenu : EActOpen;
            a.iItem = (*b.iList)[aSub]; a.iList = b.iList; a.iArg = aSub;
            break;
        case EBChips: a.iType = iHomeChips ? EActChip : EActFilter; a.iArg = aSub; break;
        case EBLib: a.iType = b.iAct; break;
        case EBMoods: a.iType = EActOpen; a.iItem = aSub ? b.iItem2 : b.iItem; if (!a.iItem) return; break;
        case EBRecent: a.iType = EActRecent; break;
        case EBMore: a.iType = EActMore; break;
        default: return;
        }
    if (aAct == EGaMenu && a.iType != EActItemMenu) return;
    if (a.iType == EActItemMenu && !a.iItem->iId->Length()) return;
    if (!HandleAction(a)) iView.DoAction(a);
    }

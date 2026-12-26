// gpu_host: see gpu_host.h
#include <imageconversion.h>
#include <aknappui.h>
#include <eikenv.h>
#include "gpu_host.h"
#include "gpu_ui.h"
#include "ui_view.h"
#include "ui_page.h"
#include "ui_log.h"
#include "thumbs.h"
#include "storage.h"

CGpuHost* CGpuHost::NewL(CUiView& aView, MUiModel& aModel)
    {
    CGpuHost* s = new (ELeave) CGpuHost(aView, aModel);
    CleanupStack::PushL(s);
    s->iLostCb = new (ELeave) CAsyncCallBack(TCallBack(LostCb, s), CActive::EPriorityStandard);
    CleanupStack::Pop(s);
    return s;
    }

CGpuHost::~CGpuHost()
    {
    Stop();
    delete iLostCb;
    }

void CGpuHost::StartL(const TRect& aRect)
    {
    if (iUi) return;
    // shortcut: laid out for 360 x 640 only, other screens keep the processor-drawn pages until
    // their layout is made
    if (CCoeEnv::Static()->ScreenDevice()->SizeInPixels() != TSize(360, 640)) User::Leave(KErrNotSupported);
    iUi = CGpuUi::NewL(*this, aRect);
    }

void CGpuHost::Stop()
    {
    if (iUi) iUi->Release();
    iUi = NULL;
    }

// ------------------------------------------------------------------ pictures and icons
TInt CGpuHost::GpuCoverSrc(const TDesC8& aId, TDes& aFile) { return iModel.CoverSrc(aId, aFile); }

CImageDecoder* CGpuHost::GpuDecoderL(RFs& aFs, const TDesC& aFile)
    {
    TBuf8<16> mime;                 // the cache files have no picture extension: the first bytes say what it is
    CThumbs::SniffMime(aFs, aFile, mime);
    return mime.Length() ? CImageDecoder::FileNewL(aFs, aFile, mime, CImageDecoder::EOptionNone)
                         : CImageDecoder::FileNewL(aFs, aFile, CImageDecoder::EOptionNone);
    }

static void IconL(CUiFonts& aFonts, TInt aIcon, TInt aSize, TUint8* aOut)
    {
    CUiCanvas* c = CUiCanvas::NewL(TSize(aSize, aSize), EColor16MU);
    c->Gc().SetBrushColor(KRgbBlack);
    c->Gc().Clear();
    TUiPainter p(c->Gc(), aFonts, aSize);
    p.Icon(aIcon, aSize / 2, aSize / 2, aSize * 9 / 10, 0xFFFFFF);
    CFbsBitmap* b = c->Bitmap();
    b->LockHeap();
    const TUint32* px = (const TUint32*)b->DataAddress();
    TInt stride = b->DataStride() / 4;
    for (TInt y = 0; y < aSize; y++)
        for (TInt x = 0; x < aSize; x++) aOut[y * aSize + x] = (TUint8)((px[y * stride + x] >> 8) & 255);
    b->UnlockHeap();
    delete c;
    }

void CGpuHost::GpuIcon(TInt aIcon, TInt aSize, TUint8* aOut)
    {
    TRAPD(e, IconL(iView.Fonts(), aIcon, aSize, aOut));
    if (e != KErrNone) Mem::FillZ(aOut, aSize * aSize);
    }

// ------------------------------------------------------------------ back into the app
void CGpuHost::GpuWatch(TGpuWatch& aOut) { iModel.Watching(aOut); }
void CGpuHost::GpuPlaceVideo(const TRect& aRect, TInt aTurn) { iModel.PlaceVideo(aRect, aTurn); }
void CGpuHost::GpuCloseWatch() { iModel.CloseWatch(); }
void CGpuHost::GpuDo(TInt aWhat, TInt aArg, const CUiItem* /*aItem*/) { iView.GpuDo(aWhat, aArg); }
TInt CGpuHost::GpuPivots() { return ETabCount; }

void CGpuHost::GpuPivotName(TInt aI, TDes& aOut)
    {
    aOut.Copy(aI == ETabHome ? _L("home") : aI == ETabExplore ? _L("subscriptions") : _L("you"));
    }

MGpuPage* CGpuHost::GpuPivotPage(TInt aI) { return iView.PivotPage(aI); }
void CGpuHost::GpuPivotOn(TInt aI) { iView.PivotOn(aI); }
TBool CGpuHost::GpuIdle() { return EFalse; }
void CGpuHost::GpuGone(MGpuPage* aPage) { iView.GpuGone(aPage); }
void CGpuHost::GpuSheetDone(TInt aRow) { iView.SheetClose(aRow); }
void CGpuHost::GpuTyped(const TDesC& /*aText*/) {}
void CGpuHost::GpuTextDone(TBool aOk, const TDesC& aText) { iView.GpuTextDone(aOk, aText); }
void CGpuHost::GpuLog(const TDesC& aText) { UiLog(_L("%S"), &aText); }
const TDesC& CGpuHost::GpuDataDir() { return StorageDataDir(); }
void CGpuHost::GpuScreen(TBool aLandscape)
    {
    iTurned = ETrue;                        // while it turns back too
    CAknAppUi* ui = static_cast<CAknAppUi*>(CEikonEnv::Static()->EikAppUi());
    TRAPD(e, ui->SetOrientationL(aLandscape ? CAknAppUiBase::EAppUiOrientationLandscape : CAknAppUiBase::EAppUiOrientationPortrait));
    TSize s = CCoeEnv::Static()->ScreenDevice()->SizeInPixels();
    UiLog(_L("gpu: screen now %dx%d (%d)"), s.iWidth, s.iHeight, e);
    iTurned = aLandscape;
    }

TBool CGpuHost::GpuTurns() { return ETrue; }
void CGpuHost::GpuLost() { if (!iLostCb->IsActive()) iLostCb->CallBack(); }

TInt CGpuHost::LostCb(TAny* aSelf)
    {
    CGpuHost* h = static_cast<CGpuHost*>(aSelf);
    h->iView.GpuRestart(++h->iFails <= 5);      // it keeps failing: back to the processor
    return 0;
    }

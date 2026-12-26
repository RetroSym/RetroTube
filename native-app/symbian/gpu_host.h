// gpu_host: the app's side of the graphics-chip screens (gpu_if.h): starts them, finds covers,
// passes what they ask on to the view and the model. Owned by CUiView.
#ifndef GPU_HOST_H
#define GPU_HOST_H
#include "gpu_if.h"
class CUiView;

class CGpuHost : public CBase, public MGpuHost
    {
public:
    static CGpuHost* NewL(CUiView& aView, MUiModel& aModel);
    ~CGpuHost();
    MGpuUi* Ui() { return iUi; }            // NULL: this phone draws with the processor
    void StartL(const TRect& aRect);
    void Stop();
    // MGpuHost
    MUiModel& GpuModel() { return iModel; }
    void GpuWatch(TGpuWatch& aOut);
    void GpuPlaceVideo(const TRect& aRect, TInt aTurn);
    void GpuCloseWatch();
    TInt GpuCoverSrc(const TDesC8& aId, TDes& aFile);
    CImageDecoder* GpuDecoderL(RFs& aFs, const TDesC& aFile);
    void GpuIcon(TInt aIcon, TInt aSize, TUint8* aOut);
    void GpuDo(TInt aWhat, TInt aArg, const CUiItem* aItem);
    TInt GpuPivots();
    void GpuPivotName(TInt aI, TDes& aOut);
    MGpuPage* GpuPivotPage(TInt aI);
    void GpuPivotOn(TInt aI);
    TBool GpuIdle();
    void GpuGone(MGpuPage* aPage);
    void GpuSheetDone(TInt aRow);
    void GpuTyped(const TDesC& aText);
    void GpuTextDone(TBool aOk, const TDesC& aText);
    void GpuLost();
    void GpuLog(const TDesC& aText);
    const TDesC& GpuDataDir();
    void GpuMoving() {}
    void GpuScreen(TBool aLandscape);
    TBool Turned() const { return iTurned; }    // the screen lies for a video: the pages are not laid out again
    TBool GpuTurns();
private:
    CGpuHost(CUiView& aView, MUiModel& aModel) : iView(aView), iModel(aModel) {}
    static TInt LostCb(TAny* aSelf);
    CUiView& iView;
    MUiModel& iModel;
    TInt iFails;
    TBool iTurned;
    MGpuUi* iUi;
    CAsyncCallBack* iLostCb;
    };
#endif

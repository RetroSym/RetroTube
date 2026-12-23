// thumbs.h: thumbnail service. Disk cache E:\Data\RetroTube\thumbs\<hash>.jpg filled through
// CNet (GetThumb priority) + a memory LRU of decoded, scaled CFbsBitmaps (CImageDecoder, one decode
// at a time). Flow: Bitmap(url,size) returns the bitmap or NULL; when NULL the thumbnail is fetched /
// decoded in the background and ThumbReady(url) fires, then call Bitmap(url,size) again.
// FilePath() gives the cached jpg for UIs that decode themselves (ThumbFile fires when it is on disk).
#ifndef YT_THUMBS_H
#define YT_THUMBS_H
#include <e32base.h>
#include <f32file.h>
#include <fbs.h>
#include <imageconversion.h>
#include "adapters.h"

class MThumbObserver
{
public:
    virtual void ThumbReady(const TDesC8& aUrl) = 0;       // bitmap decoded (or file cached for ThumbFile users)
    virtual void ThumbFailed(const TDesC8& /*aUrl*/) {}
    // not fetched (offline / dropped from the wait list): may be asked again later
    virtual void ThumbDropped(const TDesC8& /*aUrl*/) {}
};

class CThumbs : public CActive, public MNetClient
{
public:
    static CThumbs* NewL(CNetHub& aHub, RFs& aFs, const TDesC& aDir, MThumbObserver& aObs);
    ~CThumbs();
    // ETrue + path when the picture is in the disk cache. Cache files are <hash>.rytn, not .jpg,
    // so the phone's Gallery / Photos does not list video thumbnails as photos.
    TBool FilePath(const TDesC8& aUrl, TDes& aPath);
    // a cache file was written (here or by the caller, e.g. a cover cut out of a song):
    // now and then the oldest files over the limit (fewer on C:) are deleted
    void NoteWrite();
    // "image/jpeg" or "image/png" from the file's first bytes; empty when neither
    static void SniffMime(RFs& aFs, const TDesC& aPath, TDes8& aMime);
    // start fetching to disk (no decode); ThumbReady when cached. No-op if cached/pending.
    void Fetch(const TDesC8& aUrl);
    // decoded + scaled to aSize (stretch to fit); NULL = not yet (fetch/decode started). Owned by CThumbs,
    // valid until the next call to Bitmap/Trim (LRU eviction), copy to keep.
    CFbsBitmap* Bitmap(const TDesC8& aUrl, const TSize& aSize);
    void SetPaused(TBool aPaused);                          // hold decodes back while scrolling
    void SetMaxBitmaps(TInt aN) { iMaxBmp = aN; }           // default 64
    void Cancel2();                                         // drop pending fetches/decodes
    TInt Pending() const { return iPending.Count() + iWait.Count(); }
    enum { KMaxInFlight = 6, KMaxWait = 40 };
    static TUint32 Hash(const TDesC8& aUrl);
private:
    struct TBmp { HBufC8* iUrl; TSize iSize; CFbsBitmap* iBmp; TUint32 iUse; };
    struct TWant { HBufC8* iUrl; TSize iSize; };
    CThumbs(CNetHub& aHub, RFs& aFs, MThumbObserver& aObs);
    void ConstructL(const TDesC& aDir);
    virtual void NetReply(TInt aTag, TInt aErr, TInt aHttp, const TDesC8& aBody);
    void RunL();
    void DoCancel();
    TInt RunError(TInt aErr);
    void PathFor(const TDesC8& aUrl, TDes& aPath);
    TInt FindBmp(const TDesC8& aUrl, const TSize& aSize);
    void Evict();
    void StartNext();
    void FinishDecode(TInt aErr);
    void AddWant(const TDesC8& aUrl, const TSize& aSize);
    TBool Send(const TDesC8& aUrl);                         // to the net now (ETrue = sent)
    void SendWaiting();                                     // fill the free in-flight places, newest first
    void DropAll();                                         // offline: give back every waiting url
    void Migrate();                                         // once: delete the old .jpg cache files
    void TrimDisk();
    CNetHub& iHub;
    RFs& iFs;
    MThumbObserver& iObs;
    TFileName iDir;
    RPointerArray<HBufC8> iPending;      // urls being fetched (at most KMaxInFlight)
    RPointerArray<HBufC8> iWait;         // urls waiting for a place, newest last
    TInt iFailLogs;
    TInt iWrites;                        // files written since the last TrimDisk
    RArray<TBmp> iBmps;
    RArray<TWant> iWants;                // waiting for decode
    TUint32 iClock;
    TInt iMaxBmp;
    TBool iPaused;
    CImageDecoder* iDec;
    CFbsBitmap* iRaw;
    HBufC8* iDecUrl;
    TSize iDecSize;
    TInt iNextTag;
};
#endif

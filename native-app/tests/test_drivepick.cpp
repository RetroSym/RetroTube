#include "check.h"
#include "../core/drivepick.h"
using namespace yt;

static char Pick(bool e, bool f, long long eFree = -1, long long fFree = -1, bool eWr = true)
{
    DriveState d[3];
    d[0].letter = 'C'; d[0].present = true; d[0].writable = true; d[0].freeBytes = 50LL << 20;
    d[1].letter = 'E'; d[1].present = e; d[1].writable = eWr; d[1].freeBytes = eFree;
    d[2].letter = 'F'; d[2].present = f; d[2].writable = true; d[2].freeBytes = fFree;
    return PickDataDrive(d, 3);
}

int main()
{
    CHECK(Pick(true, true) == 'E');                       // 808: mass memory E:
    CHECK(Pick(true, false) == 'E');
    CHECK(Pick(false, true) == 'F');                      // 603: no E:, card is F:
    CHECK(Pick(false, false) == 'C');                     // nothing else: phone memory
    CHECK(Pick(true, true, 100, -1) == 'F');              // E: full: card
    CHECK(Pick(true, true, 100, 100) == 'C');             // both full
    CHECK(Pick(true, true, -1, -1, false) == 'F');        // E: write protected
    CHECK(Pick(true, false, 3LL << 20) == 'E');           // enough free
    {
        DriveState d[1];                                  // only C: reported, lower-case letter
        d[0].letter = 'c'; d[0].present = true; d[0].writable = true; d[0].freeBytes = 1;
        CHECK(PickDataDrive(d, 1) == 'C');
        DriveState f[1];
        f[0].letter = 'f'; f[0].present = true; f[0].writable = true; f[0].freeBytes = -1;
        CHECK(PickDataDrive(f, 1) == 'F');
        CHECK(PickDataDrive(f, 0) == 'C');
    }
    TEST_DONE("drivepick");
}

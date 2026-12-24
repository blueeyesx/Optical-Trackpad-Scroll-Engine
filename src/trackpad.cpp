#include <e32base.h>
#include <e32property.h>
#include <w32std.h>
#include <f32file.h>

const TUid KUid = { 0xE72A0001 };
_LIT(KIni, "c:\\data\\trackpad.ini");   // "ambang_ms maks_tambahan log"
_LIT(KLog, "c:\\data\\trackpad.log");
_LIT(KMutex, "TrackpadE72");

static const TUint KCodes[4] = { EKeyUpArrow, EKeyDownArrow, EKeyLeftArrow, EKeyRightArrow };
static const TInt KScans[4] = { EStdKeyUpArrow, EStdKeyDownArrow, EStdKeyLeftArrow, EStdKeyRightArrow };

class CPad : public CActive
    {
public:
    CPad() : CActive(EPriorityHigh), iThreshold(150), iMax(4), iLogging(1) { CActiveScheduler::Add(this); }

    void StartL()
        {
        User::LeaveIfError(iFs.Connect());
        ReadIni();
        if (iLogging && iLog.Replace(iFs, KLog, EFileWrite) != KErrNone) iLogging = 0;
        User::LeaveIfError(iWs.Connect());
        iGroup = RWindowGroup(iWs);
        User::LeaveIfError(iGroup.Construct(1, EFalse));
        iGroup.SetOrdinalPosition(-1);
        for (TInt i = 0; i < 4; i++)
            {
            User::LeaveIfError(iGroup.CaptureKey(KCodes[i], 0, 0));
            User::LeaveIfError(iGroup.CaptureKeyUpAndDowns(KScans[i], 0, 0));
            }
        iTimer = CPeriodic::NewL(EPriorityStandard);
        Listen();
        }

    ~CPad()
        {
        Cancel();
        delete iTimer;
        iGroup.Close();
        iWs.Close();
        iLog.Close();
        iFs.Close();
        }

private:
    void Listen() { iWs.EventReady(&iStatus); SetActive(); }
    void DoCancel() { iWs.EventReadyCancel(); }

    void RunL()
        {
        TWsEvent ev;
        iWs.GetEvent(ev);
        TInt type = ev.Type();
        if (type == EEventKey || type == EEventKeyDown || type == EEventKeyUp)
            {
            TInt focus = iWs.GetFocusWindowGroup();
            iWs.SendEventToWindowGroup(focus, ev);   // teruskan apa adanya
            if (type == EEventKey) Accelerate(*ev.Key(), focus);
            iWs.Flush();
            }
        Listen();
        }

    void Accelerate(const TKeyEvent& aKey, TInt aFocus)
        {
        if (aKey.iRepeats > 0) { Stop(); return; }  // tombol ditahan: biarkan bawaan
        TTime now;
        now.UniversalTime();
        TInt ms = I64INT(now.MicroSecondsFrom(iLast).Int64() / 1000);
        TBool same = aKey.iScanCode == iKey.iScanCode && aFocus == iFocus;
        iLast = now;
        iKey = aKey;
        iFocus = aFocus;
        if (iLogging)
            {
            TBuf8<80> line;
            line.Format(_L8("scan=%d code=%d mod=%x jeda=%d\r\n"), aKey.iScanCode, aKey.iCode, aKey.iModifiers, ms);
            iLog.Write(line);
            }
        iStreak = (same && ms >= 0 && ms < iThreshold) ? iStreak + 1 : 0;
        Stop();
        if (iStreak > 0)
            {
            iLeft = Min(iStreak * 2, iMax);
            iDelay = 25000;
            Schedule();
            }
        }

    void Schedule() { iTimer->Start(iDelay, iDelay, TCallBack(Tick, this)); }
    void Stop() { iLeft = 0; iTimer->Cancel(); }

    static TInt Tick(TAny* aSelf)
        {
        CPad& s = *static_cast<CPad*>(aSelf);
        s.iTimer->Cancel();
        if (s.iLeft <= 0 || s.iWs.GetFocusWindowGroup() != s.iFocus) return 0;
        TWsEvent ev;
        ev.SetType(EEventKey);
        ev.SetTimeNow();
        *ev.Key() = s.iKey;
        s.iWs.SendEventToWindowGroup(s.iFocus, ev);
        s.iWs.Flush();
        s.iDelay += 12000;               // melambat (inersia)
        if (--s.iLeft > 0) s.Schedule();
        return 0;
        }

    void ReadIni()
        {
        RFile f;
        if (f.Open(iFs, KIni, EFileRead) != KErrNone) return;
        TBuf8<64> buf;
        f.Read(buf);
        f.Close();
        TLex8 lex(buf);
        TInt v[3] = { iThreshold, iMax, iLogging };
        for (TInt i = 0; i < 3; i++) { lex.SkipSpace(); if (lex.Val(v[i]) != KErrNone) break; }
        iThreshold = v[0]; iMax = v[1]; iLogging = v[2];
        }

    RWsSession iWs;
    RWindowGroup iGroup;
    RFs iFs;
    RFile iLog;
    CPeriodic* iTimer;
    TTime iLast;
    TKeyEvent iKey;
    TInt iFocus, iStreak, iLeft, iDelay, iThreshold, iMax, iLogging;
    };

// Membuka aplikasi lagi = mematikan yang sedang jalan
class CQuit : public CActive
    {
public:
    CQuit() : CActive(EPriorityStandard) { CActiveScheduler::Add(this); }
    void StartL()
        {
        TSecurityPolicy pass(TSecurityPolicy::EAlwaysPass);
        RProperty::Define(KUid, 1, RProperty::EInt, pass, pass);
        User::LeaveIfError(iProp.Attach(KUid, 1));
        iProp.Subscribe(iStatus);
        SetActive();
        }
    ~CQuit() { Cancel(); iProp.Close(); }
private:
    void RunL() { CActiveScheduler::Stop(); }
    void DoCancel() { iProp.Cancel(); }
    RProperty iProp;
    };

static void RunAppL()
    {
    CActiveScheduler* sched = new (ELeave) CActiveScheduler;
    CleanupStack::PushL(sched);
    CActiveScheduler::Install(sched);
    CQuit* quit = new (ELeave) CQuit;
    CleanupStack::PushL(quit);
    quit->StartL();
    CPad* pad = new (ELeave) CPad;
    CleanupStack::PushL(pad);
    pad->StartL();
    CActiveScheduler::Start();
    CleanupStack::PopAndDestroy(3, sched);
    }

GLDEF_C TInt E32Main()
    {
    RMutex mutex;
    TInt err = mutex.CreateGlobal(KMutex);
    if (err == KErrAlreadyExists)
        {
        RProperty::Set(KUid, 1, 1);
        return KErrNone;
        }
    if (err != KErrNone) return err;
    CTrapCleanup* cleanup = CTrapCleanup::New();
    if (!cleanup) return KErrNoMemory;
    TRAP(err, RunAppL());
    delete cleanup;
    mutex.Close();
    return err;
    }

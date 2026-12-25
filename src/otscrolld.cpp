// Versi latar tanpa UI. Jalankan lagi untuk mematikan.
#include <e32base.h>
#include <e32property.h>
#include <e32keys.h>
#include <w32std.h>
#include <f32file.h>
#include <apgwgnam.h>

const TUid KSid = { 0xE72A0002 };
_LIT(KIni, "c:\\data\\otscroll.ini");
_LIT(KLog, "c:\\data\\trackpad.log");
_LIT(KMutex, "OTScrollD");

static const TUint KCodes[4] = { EKeyUpArrow, EKeyDownArrow, EKeyLeftArrow, EKeyRightArrow };
static const TInt KScans[4] = { EStdKeyUpArrow, EStdKeyDownArrow, EStdKeyLeftArrow, EStdKeyRightArrow };

// iMode: 0 = Standar, 1 = Beruntun. iPhys: tombol fisik ikut dipercepat.
struct TCfg { TInt iOn, iMode, iSens, iPhys, iLang; };

static TInt Window(const TCfg& c) { return 100 + c.iSens * 6; }   // ms

class CPad : public CActive
    {
public:
    CPad(const TCfg& aCfg, TInt aOwnGroup)
        : CActive(EPriorityHigh), iCfg(aCfg), iOwn(aOwnGroup) { CActiveScheduler::Add(this); }

    void StartL()
        {
        User::LeaveIfError(iFs.Connect());
        iLogging = iLog.Replace(iFs, KLog, EFileWrite) == KErrNone;
        User::LeaveIfError(iWs.Connect());
        iGroup = RWindowGroup(iWs);
        User::LeaveIfError(iGroup.Construct(1, EFalse));
        iGroup.SetOrdinalPosition(-1);
        // Sembunyikan jendela penangkap tombol dari daftar aplikasi latar.
        CApaWindowGroupName* name = CApaWindowGroupName::NewLC(iWs);
        name->SetHidden(ETrue);
        name->SetWindowGroupName(iGroup);
        CleanupStack::PopAndDestroy(name);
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
            iWs.SendEventToWindowGroup(focus, ev);
            if (iCfg.iOn && focus != iOwn) Handle(type, *ev.Key(), focus);
            else Stop();
            iWs.Flush();
            }
        Listen();
        }

    void Handle(TInt aType, const TKeyEvent& aKey, TInt aFocus)
        {
        if (aType == EEventKeyDown)
            {
            iDown.UniversalTime();
            iRepeated = EFalse;
            }
        else if (aType == EEventKey)
            {
            if (aKey.iRepeats > 0) { iRepeated = ETrue; Stop(); }
            else iPending = aKey;
            }
        else if (!iRepeated && aKey.iScanCode == iPending.iScanCode)
            {
            Accelerate(aFocus);
            }
        }

    void Accelerate(TInt aFocus)
        {
        TTime now;
        now.UniversalTime();
        TInt held = I64INT(now.MicroSecondsFrom(iDown).Int64() / 1000);
        TInt gap = I64INT(now.MicroSecondsFrom(iLast).Int64() / 1000);
        TBool same = iPending.iScanCode == iKey.iScanCode && aFocus == iFocus;
        iKey = iPending;
        iFocus = aFocus;
        iLast = now;
        if (iLogging)
            {
            TBuf8<80> line;
            line.Format(_L8("scan=%d tahan=%d jeda=%d\r\n"), iKey.iScanCode, held, gap);
            iLog.Write(line);
            }
        Stop();
        // Tombol fisik dikenali dari lama tekan (perkiraan).
        if (!iCfg.iPhys && held >= 80) { iStreak = 0; return; }
        iStreak = (same && gap >= 0 && gap < Window(iCfg)) ? iStreak + 1 : 0;
        if (iStreak == 0) return;
        iContinuous = iCfg.iMode == 1 && iStreak >= 2;
        if (iCfg.iMode == 0) iLeft = Min(iStreak * 2, 8);
        else iLeft = iContinuous ? 500 : 4;
        iDelay = iContinuous ? 60000 : 25000;
        Schedule();
        }

    void Schedule() { iTimer->Start(iDelay, iDelay, TCallBack(Tick, this)); }
    void Stop() { iLeft = 0; if (iTimer) iTimer->Cancel(); }

    static TInt Tick(TAny* aSelf)
        {
        CPad& s = *static_cast<CPad*>(aSelf);
        s.iTimer->Cancel();
        if (s.iLeft <= 0 || s.iWs.GetFocusWindowGroup() != s.iFocus) return 0;
        if (s.iContinuous)
            {
            // Sensor tidak melaporkan jari diangkat: berhenti bila usapan berhenti.
            TTime now;
            now.UniversalTime();
            if (I64INT(now.MicroSecondsFrom(s.iLast).Int64() / 1000) > Window(s.iCfg) + 200) return 0;
            }
        TWsEvent ev;
        ev.SetType(EEventKey);
        ev.SetTimeNow();
        *ev.Key() = s.iKey;
        s.iWs.SendEventToWindowGroup(s.iFocus, ev);
        s.iWs.Flush();
        if (!s.iContinuous) s.iDelay += 12000;
        if (--s.iLeft > 0) s.Schedule();
        return 0;
        }

    const TCfg& iCfg;
    TInt iOwn;
    RWsSession iWs;
    RWindowGroup iGroup;
    RFs iFs;
    RFile iLog;
    CPeriodic* iTimer;
    TTime iDown, iLast;
    TKeyEvent iPending, iKey;
    TInt iFocus, iStreak, iLeft, iDelay, iLogging;
    TBool iRepeated, iContinuous;
    };

class CQuit : public CActive
    {
public:
    CQuit() : CActive(EPriorityUserInput) { CActiveScheduler::Add(this); }
    void StartL()
        {
        RProperty::Define(KSid, 1, RProperty::EInt);
        User::LeaveIfError(iProp.Attach(KSid, 1));
        iProp.Subscribe(iStatus);
        SetActive();
        }
    ~CQuit() { Cancel(); iProp.Close(); }
private:
    void RunL() { CActiveScheduler::Stop(); }
    void DoCancel() { iProp.Cancel(); }
    RProperty iProp;
    };

// Berkas sama dengan versi aplikasi: aktif mode sensitivitas tombolFisik
static void LoadCfg(TCfg& c)
    {
    RFs fs;
    if (fs.Connect() != KErrNone) return;
    RFile f;
    if (f.Open(fs, KIni, EFileRead) == KErrNone)
        {
        TBuf8<64> buf;
        f.Read(buf);
        f.Close();
        TLex8 lex(buf);
        TInt v[4] = { c.iOn, c.iMode, c.iSens, c.iPhys };
        for (TInt i = 0; i < 4; i++) { lex.SkipSpace(); if (lex.Val(v[i]) != KErrNone) break; }
        c.iOn = v[0] != 0;
        c.iMode = v[1] != 0;
        c.iSens = Max(1, Min(100, v[2]));
        c.iPhys = v[3] != 0;
        }
    fs.Close();
    }

static void Tell(const TDesC& aText)
    {
    RNotifier n;
    if (n.Connect() != KErrNone) return;
    TInt button = 0;
    TRequestStatus st;
    n.Notify(_L("OT Scroll"), aText, _L("OK"), KNullDesC, button, st);
    User::WaitForRequest(st);
    n.Close();
    }

static void RunL()
    {
    CActiveScheduler* sched = new(ELeave) CActiveScheduler;
    CleanupStack::PushL(sched);
    CActiveScheduler::Install(sched);
    TCfg cfg = { 1, 0, 42, 0, 0 };
    LoadCfg(cfg);
    cfg.iMode = 1;   // versi ini khusus mode Beruntun
    CQuit* quit = new(ELeave) CQuit;
    CleanupStack::PushL(quit);
    quit->StartL();
    CPad* pad = new(ELeave) CPad(cfg, -1);
    CleanupStack::PushL(pad);
    pad->StartL();
    Tell(_L("ON"));
    CActiveScheduler::Start();
    CleanupStack::PopAndDestroy(3, sched);
    }

GLDEF_C TInt E32Main()
    {
    RMutex mutex;
    TInt err = mutex.CreateGlobal(KMutex);
    if (err == KErrAlreadyExists)
        {
        RProperty::Set(KSid, 1, 1);
        Tell(_L("OFF"));
        return KErrNone;
        }
    if (err != KErrNone) return err;
    CTrapCleanup* cleanup = CTrapCleanup::New();
    if (!cleanup) return KErrNoMemory;
    TRAP(err, RunL());
    delete cleanup;
    mutex.Close();
    return err;
    }

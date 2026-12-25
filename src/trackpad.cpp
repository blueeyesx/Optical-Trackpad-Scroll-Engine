#include <e32base.h>
#include <e32keys.h>
#include <w32std.h>
#include <f32file.h>
#include <coecntrl.h>
#include <coemain.h>
#include <aknapp.h>
#include <aknappui.h>
#include <akndoc.h>
#include <eikstart.h>
#include <eikcmds.hrh>

const TUid KUid = { 0xE72A0001 };
_LIT(KIni, "c:\\data\\otscroll.ini");
_LIT(KLog, "c:\\data\\trackpad.log");
_LIT(KMutex, "TrackpadE72");

static const TUint KCodes[4] = { EKeyUpArrow, EKeyDownArrow, EKeyLeftArrow, EKeyRightArrow };
static const TInt KScans[4] = { EStdKeyUpArrow, EStdKeyDownArrow, EStdKeyLeftArrow, EStdKeyRightArrow };

// iMode: 0 = Standar, 1 = Beruntun. iPhys: tombol fisik ikut dipercepat.
struct TCfg { TInt iOn, iMode, iSens, iPhys; };

static TInt Window(const TCfg& c) { return 100 + c.iSens * 6; }   // ms

_LIT(KOn, "ON");
_LIT(KOff, "OFF");
_LIT(KStd, "Standar");
_LIT(KBurst, "Beruntun");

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

class CMenu : public CCoeControl
    {
public:
    CMenu(TCfg& aCfg) : iCfg(aCfg), iRow(0) {}
    void ConstructL(const TRect& aRect)
        {
        CreateWindowL();
        SetRect(aRect);
        ActivateL();
        }

    TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
        {
        if (aType != EEventKey) return EKeyWasNotConsumed;
        TInt step = 0;
        TBool select = aKey.iCode == EKeyDevice3 || aKey.iCode == EKeyEnter;
        if (aKey.iCode == EKeyUpArrow) iRow = (iRow + 5) % 6;
        else if (aKey.iCode == EKeyDownArrow) iRow = (iRow + 1) % 6;
        else if (aKey.iCode == EKeyLeftArrow) step = -1;
        else if (aKey.iCode == EKeyRightArrow) step = 1;
        else if (!select) return EKeyWasNotConsumed;

        if (step || select)
            {
            if (iRow == 0) iCfg.iOn = !iCfg.iOn;
            else if (iRow == 1) iCfg.iMode = !iCfg.iMode;
            else if (iRow == 2) iCfg.iSens = Max(1, Min(100, iCfg.iSens + (step ? step : 10)));
            else if (iRow == 3) iCfg.iPhys = !iCfg.iPhys;
            else if (iRow == 4 && select) iCoeEnv->RootWin().SetOrdinalPosition(-1);
            else if (iRow == 5 && select) { Save(); User::Exit(0); }
            if (iRow < 4) Save();
            }
        DrawNow();
        return EKeyWasConsumed;
        }

    void Load()
        {
        RFile f;
        if (f.Open(iCoeEnv->FsSession(), KIni, EFileRead) != KErrNone) return;
        TBuf8<64> buf;
        f.Read(buf);
        f.Close();
        TLex8 lex(buf);
        TInt v[4] = { iCfg.iOn, iCfg.iMode, iCfg.iSens, iCfg.iPhys };
        for (TInt i = 0; i < 4; i++) { lex.SkipSpace(); if (lex.Val(v[i]) != KErrNone) break; }
        iCfg.iOn = v[0] != 0;
        iCfg.iMode = v[1] != 0;
        iCfg.iSens = Max(1, Min(100, v[2]));
        iCfg.iPhys = v[3] != 0;
        }

private:
    void Save()
        {
        RFile f;
        if (f.Replace(iCoeEnv->FsSession(), KIni, EFileWrite) != KErrNone) return;
        TBuf8<64> buf;
        buf.Format(_L8("%d %d %d %d"), iCfg.iOn, iCfg.iMode, iCfg.iSens, iCfg.iPhys);
        f.Write(buf);
        f.Close();
        }

    void Draw(const TRect&) const
        {
        CWindowGc& gc = SystemGc();
        const CFont* font = iCoeEnv->NormalFont();
        gc.UseFont(font);
        gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
        gc.SetBrushColor(KRgbWhite);
        gc.Clear(Rect());
        TInt h = font->HeightInPixels() + 10;
        for (TInt i = 0; i < 6; i++)
            {
            TBuf<48> t;
            if (i == 0) t.Format(_L("Fitur Scroll: %S"), iCfg.iOn ? &KOn : &KOff);
            else if (i == 1) t.Format(_L("Mode: %S"), iCfg.iMode ? &KBurst : &KStd);
            else if (i == 2) t.Format(_L("Sensitivitas: %d"), iCfg.iSens);
            else if (i == 3) t.Format(_L("Tombol fisik: %S"), iCfg.iPhys ? &KOn : &KOff);
            else if (i == 4) t.Copy(_L("Sembunyikan"));
            else t.Copy(_L("Matikan aplikasi"));
            gc.SetBrushColor(i == iRow ? TRgb(30, 106, 200) : KRgbWhite);
            gc.SetPenColor(i == iRow ? KRgbWhite : KRgbBlack);
            TRect r(0, i * h, Rect().Width(), (i + 1) * h);
            gc.DrawText(t, r, 5 + font->AscentInPixels(), CGraphicsContext::ELeft, 6);
            }
        gc.DiscardFont();
        }

    TCfg& iCfg;
    TInt iRow;
    };

class CTrackpadAppUi : public CAknAppUi
    {
public:
    void ConstructL()
        {
        BaseConstructL(ENoAppResourceFile | ENoScreenFurniture);
        iCfg.iOn = 1;
        iCfg.iMode = 0;
        iCfg.iSens = 42;
        iCfg.iPhys = 1;
        iMenu = new(ELeave) CMenu(iCfg);
        iMenu->ConstructL(ApplicationRect());
        iMenu->Load();
        iMenu->DrawNow();
        AddToStackL(iMenu);
        iPad = new(ELeave) CPad(iCfg, iCoeEnv->RootWin().Identifier());
        iPad->StartL();
        }

    ~CTrackpadAppUi()
        {
        delete iPad;
        if (iMenu) RemoveFromStack(iMenu);
        delete iMenu;
        }

    void HandleCommandL(TInt aCommand)
        {
        if (aCommand == EEikCmdExit) Exit();
        }

private:
    TCfg iCfg;
    CMenu* iMenu;
    CPad* iPad;
    };

class CTrackpadDocument : public CAknDocument
    {
public:
    CTrackpadDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
private:
    CEikAppUi* CreateAppUiL() { return new(ELeave) CTrackpadAppUi; }
    };

class CTrackpadApplication : public CAknApplication
    {
private:
    TUid AppDllUid() const { return KUid; }
    CApaDocument* CreateDocumentL() { return new(ELeave) CTrackpadDocument(*this); }
    };

LOCAL_C CApaApplication* NewApplication()
    {
    return new CTrackpadApplication;
    }

GLDEF_C TInt E32Main()
    {
    RMutex mutex;
    TInt err = mutex.CreateGlobal(KMutex);
    if (err != KErrNone) return err == KErrAlreadyExists ? KErrNone : err;
    return EikStart::RunApplication(NewApplication);
    }

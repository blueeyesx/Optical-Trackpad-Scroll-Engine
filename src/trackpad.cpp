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
#include <apgwgnam.h>

const TUid KUid = { 0xE72A0001 };
_LIT(KIni, "c:\\data\\otscroll.ini");
_LIT(KLog, "c:\\data\\trackpad.log");
_LIT(KMutex, "TrackpadE72");

static const TUint KCodes[4] = { EKeyUpArrow, EKeyDownArrow, EKeyLeftArrow, EKeyRightArrow };
static const TInt KScans[4] = { EStdKeyUpArrow, EStdKeyDownArrow, EStdKeyLeftArrow, EStdKeyRightArrow };

// iMode: 0 = Standar, 1 = Beruntun. iPhys: tombol fisik ikut dipercepat.
struct TCfg { TInt iOn, iMode, iSens, iPhys, iLang; };

// 0 Scroll, 1 Mode, 2 Sensitivitas, 3 Tombol, 4 Bahasa, 5 Sembunyi, 6 Matikan,
// 7 Standar, 8 Beruntun
static const TText* const KText[4][12] =
    {
    { _S("Scroll feature"), _S("Mode"), _S("Sensitivity"), _S("Physical keys"),
      _S("Language: English"), _S("Hide"), _S("Exit app"), _S("Standard"), _S("Burst"),
      _S("About"), _S("Version"), _S("Copyright") },
    { _S("Fitur Scroll"), _S("Mode"), _S("Sensitivitas"), _S("Tombol fisik"),
      _S("Bahasa: Indonesia"), _S("Sembunyikan"), _S("Matikan aplikasi"), _S("Standar"), _S("Beruntun"),
      _S("Tentang"), _S("Versi"), _S("Hak Cipta") },
    { _S("Fungsi Tatal"), _S("Mod"), _S("Kepekaan"), _S("Kekunci fizikal"),
      _S("Bahasa: Melayu"), _S("Sembunyikan"), _S("Tutup aplikasi"), _S("Biasa"), _S("Berterusan"),
      _S("Perihal"), _S("Versi"), _S("Hak Cipta") },
    { _S("Desplazamiento"), _S("Modo"), _S("Sensibilidad"), _S("Teclas f\x00edsicas"),
      _S("Idioma: Espa\x00f1ol"), _S("Ocultar"), _S("Salir"), _S("Normal"), _S("Continuo"),
      _S("Acerca de"), _S("Versi\x00f3n"), _S("Copyright") }
    };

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

class CMenu : public CCoeControl
    {
public:
    CMenu(TCfg& aCfg) : iCfg(aCfg), iRow(0), iAbout(EFalse) {}
    void ConstructL(const TRect& aRect)
        {
        CreateWindowL();
        SetRect(aRect);
        ActivateL();
        }

    TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
        {
        if (aType != EEventKey) return EKeyWasNotConsumed;
        if (iAbout)   // tombol apa saja kembali ke pengaturan
            {
            iAbout = EFalse;
            DrawNow();
            return EKeyWasConsumed;
            }
        TInt step = 0;
        TBool select = aKey.iCode == EKeyDevice3 || aKey.iCode == EKeyEnter;
        if (aKey.iCode == EKeyUpArrow) iRow = (iRow + 7) % 8;
        else if (aKey.iCode == EKeyDownArrow) iRow = (iRow + 1) % 8;
        else if (aKey.iCode == EKeyLeftArrow) step = -1;
        else if (aKey.iCode == EKeyRightArrow) step = 1;
        else if (!select) return EKeyWasNotConsumed;

        if (step || select)
            {
            if (iRow == 0) iCfg.iOn = !iCfg.iOn;
            else if (iRow == 1) iCfg.iMode = !iCfg.iMode;
            else if (iRow == 2) iCfg.iSens = Max(1, Min(100, iCfg.iSens + (step ? step : 10)));
            else if (iRow == 3) iCfg.iPhys = !iCfg.iPhys;
            else if (iRow == 4) iCfg.iLang = (iCfg.iLang + (step < 0 ? 3 : 1)) % 4;
            else if (iRow == 5 && select) iAbout = ETrue;
            else if (iRow == 6 && select) iCoeEnv->RootWin().SetOrdinalPosition(-1);
            else if (iRow == 7 && select) { Save(); User::Exit(0); }
            if (iRow < 5) Save();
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
        TInt v[5] = { iCfg.iOn, iCfg.iMode, iCfg.iSens, iCfg.iPhys, iCfg.iLang };
        for (TInt i = 0; i < 5; i++) { lex.SkipSpace(); if (lex.Val(v[i]) != KErrNone) break; }
        iCfg.iOn = v[0] != 0;
        iCfg.iMode = v[1] != 0;
        iCfg.iSens = Max(1, Min(100, v[2]));
        iCfg.iPhys = v[3] != 0;
        iCfg.iLang = Max(0, Min(3, v[4]));
        }

private:
    void Save()
        {
        RFile f;
        if (f.Replace(iCoeEnv->FsSession(), KIni, EFileWrite) != KErrNone) return;
        TBuf8<64> buf;
        buf.Format(_L8("%d %d %d %d %d"), iCfg.iOn, iCfg.iMode, iCfg.iSens, iCfg.iPhys, iCfg.iLang);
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
        TInt h = Rect().Height() / 9;   // judul + 8 baris selalu muat
        TInt base = (h + font->AscentInPixels()) / 2;
        gc.SetPenColor(KRgbBlack);
        gc.DrawText(_L("OT Scroll"), TRect(0, 0, Rect().Width(), h),
                    base, CGraphicsContext::ECenter, 0);
        const TText* const* x = KText[iCfg.iLang];
        if (iAbout)
            {
            TBuf<48> line;
            for (TInt n = 0; n < 3; n++)
                {
                if (n == 0) line.Copy(_L("(Optical Trackpad Scroll)"));
                else if (n == 1) { line.Copy(TPtrC(x[10])); line.Append(_L(": 2.2")); }
                else { line.Copy(TPtrC(x[11])); line.Append(_L(" \x00a9 2026 NRetro")); }
                gc.DrawText(line, TRect(0, (n + 2) * h, Rect().Width(), (n + 3) * h),
                            base, CGraphicsContext::ECenter, 0);
                }
            gc.DiscardFont();
            return;
            }
        for (TInt i = 0; i < 8; i++)
            {
            TBuf<48> t;
            t.Copy(TPtrC(x[i == 5 ? 9 : (i > 5 ? i - 1 : i)]));
            if (i < 4)
                {
                t.Append(_L(": "));
                if (i == 2) t.AppendNum(iCfg.iSens);
                else if (i == 1) t.Append(TPtrC(x[iCfg.iMode ? 8 : 7]));
                else t.Append((i == 0 ? iCfg.iOn : iCfg.iPhys) ? _L("ON") : _L("OFF"));
                }
            gc.SetBrushColor(i == iRow ? TRgb(30, 106, 200) : KRgbWhite);
            gc.SetPenColor(i == iRow ? KRgbWhite : KRgbBlack);
            TRect r(0, (i + 1) * h, Rect().Width(), (i + 2) * h);
            gc.DrawText(t, r, base, CGraphicsContext::ELeft, 6);
            }
        gc.DiscardFont();
        }

    TCfg& iCfg;
    TInt iRow;
    TBool iAbout;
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
        iCfg.iLang = 0;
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
        if (aCommand == 0x100) Exit();   // 0x100 = EEikCmdExit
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

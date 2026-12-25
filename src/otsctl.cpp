// Ikon menu: menyalakan bila mati, mematikan bila aktif.
#include <e32base.h>
#include <e32property.h>

static void Run()
    {
    RMutex m;
    TBool running = m.OpenGlobal(_L("OTScrollD")) == KErrNone;
    if (running) m.Close();
    if (!running)
        {
        RProcess p;
        if (p.Create(_L("otscrolld.exe"), KNullDesC) == KErrNone)
            {
            p.Resume();
            p.Close();
            }
        return;   // program latar menampilkan "ON" sendiri
        }
    const TUid sid = { 0xE72A0002 };
    RProperty::Set(sid, 1, 1);
    _LIT(KText, "OFF");
    RNotifier n;
    if (n.Connect() != KErrNone) return;
    TInt button = 0;
    TRequestStatus st;
    n.Notify(_L("OT Scroll"), KText, _L("OK"), KNullDesC, button, st);
    User::WaitForRequest(st);
    n.Close();
    }

GLDEF_C TInt E32Main()
    {
    CTrapCleanup* cleanup = CTrapCleanup::New();
    Run();
    delete cleanup;
    return KErrNone;
    }

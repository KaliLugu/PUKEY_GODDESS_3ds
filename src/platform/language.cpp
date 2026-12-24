#include "language.hpp"

#include <3ds.h>

Language consoleLanguage() {
#ifdef AUTOTEST_LANGUAGE
    return Language::AUTOTEST_LANGUAGE; // make 3ds AUTOTEST=1 AUTOTEST_LANGUAGE=Spanish
#endif
    u8 code = CFG_LANGUAGE_EN;
    if (R_FAILED(cfguInit())) return Language::English;
    if (R_FAILED(CFGU_GetSystemLanguage(&code))) code = CFG_LANGUAGE_EN;
    cfguExit();
    return code == CFG_LANGUAGE_FR ? Language::French : code == CFG_LANGUAGE_ES ? Language::Spanish : Language::English;
}

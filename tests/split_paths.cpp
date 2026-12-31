// Compile as a syntax-only test with VitaSDK in both configurations.
#include "base.hpp"
#include <string_view>
using namespace std::literals;
static_assert(pg::userdir=="ux0:data/PGST00001/"sv,"Both editions must share the same save directory.");
#ifdef PGST_EXTERNAL_DATA
static_assert(pg::content=="ux0:data/PukeyGoddess/"sv,"Split build must read the external banks.");
#else
static_assert(pg::content=="app0:assets/"sv,"The standalone VPK must remain self-contained.");
#endif

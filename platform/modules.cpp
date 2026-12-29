// The one lifted module: the game's exe (tools/lift.sh uses --tag nights).
#include "recomp/modules.h"
extern "C" {
extern const RecompFnEntry recomp_nights_fn_table[];
extern const uint32_t recomp_nights_fn_count;
extern const RecompImport recomp_nights_import_table[];
extern const uint32_t recomp_nights_import_count;
extern const RecompImageInfo recomp_nights_image_info;
}
namespace rt {
Module g_modules[] = {{"nights", "Nights.exe", &recomp_nights_image_info, recomp_nights_fn_table,
                       &recomp_nights_fn_count, recomp_nights_import_table, &recomp_nights_import_count}};
const int g_module_count = 1;
}

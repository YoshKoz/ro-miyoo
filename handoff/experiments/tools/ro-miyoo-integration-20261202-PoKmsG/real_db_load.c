#include "core.h"
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc != 2 || !ro_db_load(argv[1])) return 1;
    printf("mobs=%d claymore_atk=%d horn_view=%d card_type=%d\n",
           ro_mon_count(), ro_item_weapon_atk(1163), ro_item_view_id(5013), ro_item_def(4005)->type);
    return ro_mon_count() != 526 || ro_item_weapon_atk(1163) != 180 ||
           ro_item_view_id(5013) <= 0 || ro_item_def(4005)->type != RO_ITEM_CARD;
}

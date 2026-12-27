// SPDX-License-Identifier: AGPL-3.0-or-later
void CreateEventEntity(Entity* entityParent, s32 entityId, s32 params) {
    Entity* entity;
    s32 i;

    for (i = 0; i < 3; i++) {
        entity = &g_Entities[5 + i];
        if (!entity->entityId) {
            break;
        }
    }

    if (!entity->entityId) {
        DestroyEntity(entity);
        entity->entityId = entityId;
        entity->zPriority = entityParent->zPriority;
        entity->facingLeft = entityParent->facingLeft;
        entity->flags = FLAG_KEEP_ALIVE_OFFCAMERA;
        entity->posX.val = entityParent->posX.val;
        entity->posY.val = entityParent->posY.val;
        // Not necessarily making batFamBlueTrail here, but
        // that's an Ext that works. Just needs parent at 0x8C.
#ifdef PLATFORM_64BIT
        // With wider pointers these are not at the same place anymore, and
        // the demon and the nose demon read it from here.
        entity->ext.factory.parent = entityParent;
#else
        entity->ext.batFamBlueTrail.parent = entityParent;
#endif
        entity->params = params;
    }
}

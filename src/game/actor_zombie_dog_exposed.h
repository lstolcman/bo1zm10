#pragma once
#include "actor.h"

// zombies: lane x3 - zombie_dog exposed think (SP 0x004d5950).
actor_think_result_t __fastcall Actor_ZombieDog_Exposed_Think(actor_s *self);

// Task 79: record a Hellhound bite result for the stuck detector. A dog that keeps biting
// but never hits its target (wall/other player in front) must still be repositioned; a dog
// that hits its target must not be.
void Dog_NoteMeleeResult(actor_s *self, gentity_s *hitEnt);

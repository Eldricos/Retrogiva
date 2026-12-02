// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/hud.h"
#include <iostream>
int main(){std::string error;if(!retrogiva::hud::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"HUD PASS layout=1 reticle=1 damage=1 reload=1 defeat=1 completion=1\n";return 0;}

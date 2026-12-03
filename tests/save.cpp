// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/save.h"
#include <iostream>
int main(){std::string error;if(!retrogiva::game::save::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE CODEC PASS roundtrip=1 version=1 scene=1 malformed=1 duplicate=1 transactional=1\n";}

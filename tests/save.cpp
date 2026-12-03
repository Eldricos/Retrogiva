// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/save.h"
#include <iostream>
int main(int argc,char** argv){if(argc==2&&std::string_view(argv[1])=="filesystem"){std::string error;if(!retrogiva::game::save::validateFilesystem(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE FILESYSTEM PASS create=1 replace=1 reject=1 preserve=1 cleanup=1 fingerprint=1\n";return 0;}std::string error;if(!retrogiva::game::save::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SAVE CODEC PASS roundtrip=1 version=1 scene=1 malformed=1 duplicate=1 transactional=1\n";}

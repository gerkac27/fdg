// HNMP — точка входа игрового модуля.
// Без этой строки UE4 не зарегистрирует основной игровой модуль проекта.
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, HNMPProto, "HNMPProto");

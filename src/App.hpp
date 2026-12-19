#pragma once

#include "pch.h"

#include "AppOptions.hpp"

class App : public Obj {
public:
  i32 run(const AppOptions& options);
};

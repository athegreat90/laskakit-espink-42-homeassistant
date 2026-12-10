#pragma once

#include "Canvas4C.h"
#include "DashboardLayout.h"

class DashboardRenderer {
public:
    static void render(Canvas4C& canvas, const DashboardViewModel& vm);
};

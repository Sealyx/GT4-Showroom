#pragma once
#include "VehicleFiles.hpp"
#include <vector>
namespace gt4
{
    struct VehicleDataFacts
    {
        int id = 0, paintCount = 0;
        std::string model, name, texture, nameKey, handling;
        bool handlingValid = true, paintRequired = false, badPalette = false, vanilla = false, audioRequired = false,
             resident = false, nameResolved = true;
    };
    struct VehicleDataResult
    {
        bool unsafe = false;
        std::vector<std::string> issues;
    };
    inline VehicleDataResult inspectVehicleData(const VehicleDataFacts& f, const VehicleFiles* files)
    {
        VehicleDataResult result;
        if (!f.handlingValid)
        {
            result.issues.push_back("missing or invalid loaded handling");
            result.unsafe = true;
        }
        if (files && !files->handling.empty() && !f.handling.empty() && !files->handling.count(lowerName(f.handling)))
        {
            result.issues.push_back("named handling definition not found: " + f.handling);
            if (!f.resident)
                result.unsafe = true;
        }
        if (f.model.empty())
            result.issues.push_back("registered model name unavailable");
        const auto name = lowerName(f.model);
        if (files && files->complete && !name.empty())
        {
            if (!files->assets.count(name + ".dff"))
            {
                result.issues.push_back(f.resident ? "DFF source not found; model is already resident"
                                                   : "DFF not found in loose files or IMG directories");
                result.unsafe = result.unsafe || !f.resident;
            }
            const auto texture = lowerName(f.texture);
            if (!texture.empty() && !files->assets.count(texture + ".txd"))
            {
                result.issues.push_back("TXD source not found: " + texture +
                                        (f.resident ? "; model is already resident" : ""));
                result.unsafe = result.unsafe || !f.resident;
            }
        }
        // absent combination list should be vaild for vehicles with a single paint channel
        if (f.badPalette)
        {
            result.issues.push_back("paint combination references an unreadable palette color");
            result.unsafe = true;
        }
        if (!f.model.empty() && !f.nameResolved && !(files && files->gxt.count(lowerName(f.nameKey))))
            result.issues.push_back("model has no resolved GXT display-name entry");
        if (files && !files->audio.empty() && !f.vanilla && !name.empty() && f.audioRequired &&
            !files->audio.count(name))
            result.issues.push_back("no explicit vehicle-audio row found; inherited audio is not verified");
        return result;
    }
}


#pragma once

void DriveVehicle(size_t vi, float moveX, float moveY, float turnIn, float pitchIn, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);

void SettleEmptyVehicles(float dt, const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                         std::vector<PlacedInstance>& placedRef);

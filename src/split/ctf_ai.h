
static bool CtfAiTeamActive(int team);

static bool CtfAiUnitGoal(size_t unitIdx, AIUnitState& au, const PlacedInstance& pi, float deltaSec,
                          Vector3& dest, float& stopRadius, bool& carrying);

static void CtfAiCensusTick(float deltaSec);

static bool CtfAiRefusesVehicles(const AIUnitState& au);

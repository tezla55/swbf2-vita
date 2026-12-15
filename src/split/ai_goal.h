
static void AiGoalManagerTick(float deltaSec, const std::vector<PlacedInstance>& placedRef);

static bool AiGoalModeOrderActive(const AIUnitState& au);
static void AiGoalModeAgentTick(size_t idx, const std::vector<PlacedInstance>& placedRef);

static void AiGoalCensusTick(float deltaSec, const std::vector<PlacedInstance>& placedRef);

static bool AiGoalTeamConquest(int team);

static bool AiGoalOldToken();

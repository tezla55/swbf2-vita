
#pragma once

void SetOwnerVoice(int owner, int clip, float gain, float rate, bool startIfIdle);
void StopOwnerVoices(int owner);
void UpdateVehicleEngineSounds(float dt, const Vector3& listener, const std::vector<PlacedInstance>& placedRef);

Vector4 QuatNormalize4(const Vector4& q);
void SeatAimerOffsets(const VehicleClassDef::GunSeat& gs, const VehicleClassDef::GunSeat::Aimer& a,
                      float seatYaw, float seatPitch, float& yawOff, float& pitchOff);
bool GunnerSeatWorld(const VehicleState& v, const VehicleClassDef& d, int seat1, const std::vector<ModelData>& uniqueModels,
                     const std::vector<PlacedInstance>& placedRef, Vector3& outPos);
void VehicleLaunchWatch(float dt, const std::vector<PlacedInstance>& placedRef);
void UpdateVehiclePoses(float dt, const Vector3& camPos, std::vector<ModelData>& uniqueModels,
                        const std::vector<PlacedInstance>& placedRef);
bool DriverSeatWorld(const VehicleState& v, const VehicleClassDef& d, const std::vector<ModelData>& uniqueModels,
                     const std::vector<PlacedInstance>& placedRef, Vector3& outPos);
void SeatNinePoseFrames(const VehicleState& v, const VehicleClassDef::GunSeat& gs, int g, float& f1, float& f2, float& w);
Vector4 GunnerSeatRotation(const VehicleState& v, int seat1, const std::vector<PlacedInstance>& placedRef);
void SyncVehicleRiders(const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);

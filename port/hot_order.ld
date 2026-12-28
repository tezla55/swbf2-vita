/* Copyright (C) 2014-2026 Free Software Foundation, Inc.
   Copying and distribution of this script, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  */
OUTPUT_FORMAT("elf32-littlearm", "elf32-bigarm", "elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_start)
SEARCH_DIR("=//arm-vita-eabi/lib"); SEARCH_DIR("=/usr/local/lib"); SEARCH_DIR("=/lib"); SEARCH_DIR("=/usr/lib");
SECTIONS
{
  PROVIDE (__executable_start = SEGMENT_START("text-segment", 0x81000000));
  . = SEGMENT_START("text-segment", 0x81000000);
  .note.gnu.build-id  : { *(.note.gnu.build-id) }
  .interp         : { *(.interp) }
  .hash           : { *(.hash) }
  .gnu.hash       : { *(.gnu.hash) }
  .dynsym         : { *(.dynsym) }
  .dynstr         : { *(.dynstr) }
  .gnu.version    : { *(.gnu.version) }
  .gnu.version_d  : { *(.gnu.version_d) }
  .gnu.version_r  : { *(.gnu.version_r) }
  .rel.dyn        :
    {
      *(.rel.init)
      *(.rel.text .rel.text.* .rel.gnu.linkonce.t.*)
      *(.rel.fini)
      *(.rel.rodata .rel.rodata.* .rel.gnu.linkonce.r.*)
      *(.rel.data.rel.ro .rel.data.rel.ro.* .rel.gnu.linkonce.d.rel.ro.*)
      *(.rel.data .rel.data.* .rel.gnu.linkonce.d.*)
      *(.rel.tdata .rel.tdata.* .rel.gnu.linkonce.td.*)
      *(.rel.tbss .rel.tbss.* .rel.gnu.linkonce.tb.*)
      *(.rel.ctors)
      *(.rel.dtors)
      *(.rel.got)
      *(.rel.bss .rel.bss.* .rel.gnu.linkonce.b.*)
      PROVIDE_HIDDEN (__rel_iplt_start = .);
      *(.rel.iplt)
      PROVIDE_HIDDEN (__rel_iplt_end = .);
    }
  .rela.dyn       :
    {
      *(.rela.init)
      *(.rela.text .rela.text.* .rela.gnu.linkonce.t.*)
      *(.rela.fini)
      *(.rela.rodata .rela.rodata.* .rela.gnu.linkonce.r.*)
      *(.rela.data .rela.data.* .rela.gnu.linkonce.d.*)
      *(.rela.tdata .rela.tdata.* .rela.gnu.linkonce.td.*)
      *(.rela.tbss .rela.tbss.* .rela.gnu.linkonce.tb.*)
      *(.rela.ctors)
      *(.rela.dtors)
      *(.rela.got)
      *(.rela.bss .rela.bss.* .rela.gnu.linkonce.b.*)
      PROVIDE_HIDDEN (__rela_iplt_start = .);
      *(.rela.iplt)
      PROVIDE_HIDDEN (__rela_iplt_end = .);
    }
  .rel.plt        :
    {
      *(.rel.plt)
    }
  .rela.plt       :
    {
      *(.rela.plt)
    }
  .init           :
  {
    KEEP (*(SORT_NONE(.init)))
  }
  .plt            : { *(.plt) }
  .iplt           : { *(.iplt) }
  .gnu.sgstubs    : { *(.gnu.sgstubs*) }
  .text           :
  {
    *(.text._ZNK14pcNormalShader12GetShaderDefEv)
    *(.text._ZZN14PropObjectMesh6RenderEPK9RedCamerafjEN12TriggerSound4CallEPv)
    *(.text._ZdlPvj)
    *(.text._ZN3HUD21ElementVehicleSeating20UpdateSeatingMarkersEPK9CharacterPK10GameObject)
    *(.text._ZNK15ZephyrAnimJoint17DecompTranToFrameER10PblVector3tRNS_15DecompTranStateE)
    *(.text._ZN3HUD7Element9UpdateAllEf)
    *(.text._ZN7R0Front24SetVertexShaderConstantFEjPKfj)
    *(.text._ZL7R0MtPutjj)
    *(.text.memcmp)
    *(.text._ZN15RedGroupElement18RenderUsingContextERK9PblMatrixRK8RedColor)
    *(.text._ZN19RedInterfaceElement6RenderERK9PblMatrixRK8RedColor)
    *(.text._ZN13EntitySoldier20UpdateWeaponAndAimerEf)
    *(.text._ZN12Controllable8AIThread6UpdateEf)
    *(.text._ZN11EntityHover4MoveERK9PblMatrix)
    *(.text._ZN11UnitCmdInfoC1E21UnitControllerCommand22ConstCommandPostHandle)
    *(.text._ZN16CollisionManager23GetObjectsRangeCallbackEPK14TreeGridObjectP20TreeGridCallbackDataRf)
    *(.text._ZN10PathFinder31FindClosestObstacleIntersectionERK10PblVector3S2_fiPPK8ObstaclePfbS6_i)
    *(.text._ZN8TreeGrid14CallbackOnRectERK10PblVector3S2_PFbPK14TreeGridObjectP20TreeGridCallbackDataRfES7_)
    *(.text._ZN8TreeGrid15ProcessCellRectEiPFbPK14TreeGridObjectP20TreeGridCallbackDataRfES4_S5_RK10PblVector3SA_)
    *(.text._ZN13CollisionUtil17CollideSphereAABBERK10PblVector3fS2_S2_)
    *(.text._ZN7R0Front23SetPixelShaderConstantFEjPKfj)
    *(.text._ZN3HUD16ElementBarBitmap6UpdateEf)
    *(.text._ZN3HUD7Element6UpdateEf)
    *(.text._ZNK3HUD8Envelope8GetPhaseEv)
    *(.text._ZN15CollisionObject6RayHitERK10PblVector3S2_fPS0_Pibf)
    *(.text._ZNK14CollisionModel6RayHitERK9PblMatrixPK7RedPoseRK10PblVector3S8_fPS6_Pibf)
    *(.text.D3DXVec3TransformNormal)
    *(.text._ZNK14CollisionModel22CheckForCollision_SSSCEP15CollisionObjectS1_P10RestrictorP25CollisionOptimizationInfo)
    *(.text.D3DXMatrixMultiply)
    *(.text._ZN13CollisionUtil9RayHitBoxERK10PblVector3S2_fRK9PblMatrixfffPS0_)
    *(.text._Z32FindAACenteredBoxRayIntersectionRK10PblVector3S1_ffffRf)
    *(.text._ZN22CollisionBodyPrimitive6RayHitEPK7RedPoseRK10PblVector3S5_fPS3_f)
    *(.text._ZNK15ZephyrAnimJoint17DecompQuatToFrameER13PblQuaterniontRNS_15DecompQuatStateE)
    *(.text._ZN14pcNormalShader14GetShaderChainEPP11pcRedShadertPK10RenderItem)
    *(.text._ZN13EntitySoldier4MoveERK9PblMatrixRK10PblVector3)
    *(.text._ZN8TreeGrid16CallbackOnSphereERK10PblVector3fPFbPK14TreeGridObjectP20TreeGridCallbackDataRfES7_)
    *(.text._ZN8TreeGrid17ProcessCellSphereEiPFbPK14TreeGridObjectP20TreeGridCallbackDataRfES4_S5_RK10PblVector3f)
    *(.text._ZNK13EntitySoldier15RenderTrackableEj)
    *(.text._ZN17pcRedVertexBuffer28FlushAllDynamicVertexBuffersEv)
    *(.text._ZdlPv)
    *(.text._ZN11RedRenderer19internalRenderProg1EP10RenderItemjj)
    *(.text._ZN26pcRedVertexShaderConstants6UpdateEv)
    *(.text._ZN11RedRenderer22internalShaderBeginEndEP10RenderItemjj)
    *(.text.Stage4ProfLeave)
    *(.text._ZN15pcShaderSegment6RenderEPK9PblMatrixS2_ijRK8RedColorP15RedShadingState)
    *(.text._ZN11RedRenderer17pcRenderPrimitiveEP14pcRedPrimitiveP11pcRedShaderRK9PblMatrixRK8RedColorjPS5_jP15RedShadingState)
    *(.text._ZN11RedRenderer7pcFlushEj)
    *(.text._ZN11RedRenderer22internalRenderFromHeapINS_8SortHeapEEEvRT_)
    *(.text._ZN4util8HeapPop_INS_9TKeyPair_IP10RenderItemjEENS_6VectorIS4_NS_9BaseArrayIS4_NS_14TNewArrayAllocIS4_EEEEEENS_11GreaterEqOpIS4_EEEEvRT0_i)
    *(.text._ZN10RenderItem4FreeEv)
    *(.text._ZN11RedRenderer23internalRenderImmediateEP10RenderItem)
    *(.text._ZN11RedRenderer8SortHeap4PushEP10RenderItemj)
    *(.text._ZN4util11HeapInsert_INS_9TKeyPair_IP10RenderItemjEENS_6VectorIS4_NS_9BaseArrayIS4_NS_14TNewArrayAllocIS4_EEEEEENS_11GreaterEqOpIS4_EEEEvRT0_iRKT_)
    *(.text._ZN15TransparentHeapIP10RenderItemjE4PushERS1_j)
    *(.text._ZN11RedRenderer22internalShaderBeginEndEv)
    *(.text._ZN11RedRenderer21internalStateStackPopEv)
    *(.text.Stage2Log)
    *(.text._Z14R0ItemOpaqueATPK10RenderItem)
    *(.text.R0LogDropped)
    *(.text._ZN11RedRenderer22internalRenderFromHeapI15TransparentHeapIP10RenderItemjEEEvRT_)
    *(.text._ZNK14pcNormalShader12Render_Prog1EPK10RenderItemj)
    *(.text._ZNK14pcRedPrimitive4DrawEv)
    *(.text._ZN2dx15StateManager_DX10FlushStateEv)
    *(.text._ZN2dx15StateManager_DX13FlushStateEx_Ev)
    *(.text._ZN11RedRenderer16pcSetRenderStateE19_D3DRENDERSTATETYPEm)
    *(.text._ZN11RedRenderer17pcSetSamplerStateEj20_D3DSAMPLERSTATETYPEj)
    *(.text._ZN11RedRenderer12pcSetTextureEjPK10RedTexture)
    *(.text._ZN11RedRenderer29pcUnlockVertexShaderConstantsEP33pcRedVertexShaderConstantRegister)
    *(.text._ZN11RedRenderer17pcSetStreamSourceEjPK17pcRedVertexBuffer)
    *(.text._ZN11RedRenderer12pcLoadFormatEPK17pcRedVertexFormat)
    *(.text._ZN11RedRenderer20pcSetFogForBlendModeENS_16FOGFORBLEND_MODEE)
    *(.text._ZN11RedRenderer12pcSetIndicesEPK16pcRedIndexBuffer)
    *(.text._ZN11RedRenderer20SetMultiplicativeFogEi)
    *(.text.RedFreeToHeap)
    *(.text._Z21RedFreeToHeapInternaliPvj)
    *(.text.R0HeapEnter)
    *(.text._ZN3HUD19ElementBarSegmented8SetValueEf)
    *(.text.D3DXMatrixRotationZ)
    *(.text._ZNK3HUD16ElementGroupBase20GetHeightPixelsFloatEv)
    *(.text._ZN11PropCluster6RenderEhfj)
    *(.text._ZN3HUD10ElementMap6UpdateEf)
    *(.text._ZN16CollisionManager11RayCallbackEPK14TreeGridObjectP20TreeGridCallbackDataRf)
    *(.text._ZN10EntityProp6RenderEhfj)
    *(.text._ZN3Fsm9FSMUpdateEfb)
    *(.text._ZN8TreeGrid17CallbackOnLazyRayERK10PblVector3S2_PFbPK14TreeGridObjectP20TreeGridCallbackDataRfES7_)
    *(.text._ZN8TreeGrid14ProcessCellRayEiPFbPK14TreeGridObjectP20TreeGridCallbackDataRfES4_S5_RK10PblVector3SA_f)
    *(.text._ZN17pcRedVertexFormat6CreateEjPK18_D3DVERTEXELEMENT9)
    *(.text._ZN7R0Front10SetTextureEmP21IDirect3DBaseTexture9)
    *(.text._ZN12ChunkCluster6UpdateEf)
    *(.text._Znwj)
    *(.text._Z24RedAllocFromHeapInternalijb)
    *(.text._ZNK14pcNormalShader11Begin_Prog1Ejj)
    *(.text._ZN14R0VertexBuffer4LockEjjPPvm)
    *(.text._ZN15CollisionObject17CheckForCollisionEPS_P10RestrictorP25CollisionOptimizationInfo)
    *(.text._ZNK9GameModel6RenderEhfPK9PblMatrixPK7RedPoseRK8RedColorjP14RedShadingPose)
    *(.text._ZN13EntityTerrain17CheckForCollisionEP15CollisionObjectP10Restrictor)
    *(.text._ZNK14CollisionModel14CollideTerrainEP15CollisionObjectRK9PblMatrixPK7RedPose)
    *(.text._ZNK13CollisionBody14GetWorldMatrixERK9PblMatrixPK7RedPose)
    *(.text._ZNK13CollisionMesh6RayHitERK10PblVector3S2_fPS0_)
    *(.text._ZNK13CollisionMesh7_RayHitERK10PblVector3S2_fP17CollisionTreeNodeRK13CollisionAABBRfPS4_)
    *(.text._ZNK13CollisionMesh12_RayTestAABBERK10PblVector3S2_fRK13CollisionAABBRS0_)
    *(.text._ZN7R0Front10SetIndicesEP21IDirect3DIndexBuffer9)
    *(.text._ZL14propagatemarksP7GCState)
    *(.text._ZN14R0VertexBuffer6UnlockEv)
    *(.text._ZN7R0Front15SetStreamSourceEjP22IDirect3DVertexBuffer9jj)
    *(.text._ZN3HUD16ElementGroupBase13EventRotationERKNS_5EventEPv)
    *(.text._ZN16RedBitmapElement18RenderUsingContextERK9PblMatrixRK8RedColor)
    *(.text._ZNK11RedSkeleton9SetupPoseER7RedPose)
    *(.text._ZNK8RedModel6RenderEPK9PblMatrixPK7RedPoseRK8RedColorjP14RedShadingPose)
    *(.text.D3DXVec3TransformCoord)
    *(.text._ZNK9RedCamera14ClassifySphereERK10PblVector3ff)
    *(.text._ZN8RedLight16GetLightingStateERK9PblSphereibbb)
    *(.text._ZN15RedShadowRegion15GetShadowValuesERK10PblVector3fPfR15RedAmbientLightRjRf)
    *(.text._ZN9LensFlare8EmitRingI21FlareCompressedVertexEEvRPT_RK10PblVector3ffffRK8RedColorSA_SA_iff)
    *(.text._ZN7PblMath6SinCosEPfS0_f)
    *(.text._ZNK19ParticleTransformer19PositionTransformer6UpdateER10PblVector3S2_ff)
    *(.text._ZNK15ZephyrAnimJoint17DecompTranToFrameER10PblVector3tRNS_15DecompTranStateE.part.0)
    *(.text._ZN11RedKeyboard6UpdateEf)
    *(.text._ZNK22CollisionBodyPrimitive16ReceiveCollisionERK9PblMatrixRK18CollisionPrimitiveP15CollisionObjectS2_S7_P10Restrictor)
    *(.text._ZN8GameLoop6UpdateEff)
    *(.text._ZN10FLRenderer6RenderEv)
    *(.text._ZN6Thread9UpdateAllEfbb)
    *(.text._ZN11ThreadGroup6UpdateEf)
    *(.text._ZN15RedSceneManager7_RenderEjPK9RedCamera)
    *(.text._ZN13RedSceneAABox6RenderEji)
    *(.text._Z12RenderObjectP14RedSceneObjectji)
    *(.text._ZN14RedSceneCamera12ClassifyAABBEjRK10PblVector3S2_i)
    *(.text._ZNK18RedInterfaceScreen6RenderEv)
    *(.text._ZN15RedSceneManager25_RenderTransparentObjectsEj)
    *(.text._Z15R0NearFadeAlphaP14RedSceneObjectj)
    *(.text._ZN13RedLodManager6RenderEj)
    *(.text._ZN10FLRenderer21GetNearSceneFadeStartEv)
    *(.text._ZN14RedSceneCamera14ClassifySphereERK10PblVector3fi)
    *(.text._ZN12AIDifficulty11GetIntSkillEPK14UnitControllerb)
    *(.text._ZN17ControllerManager6UpdateEf)
    *(.text._ZN19RedInterfaceElement6RenderERK9PblMatrixRK8RedColor.part.0)
    *(.text._ZN14RedSceneObject20UpdateOcclusionQueryEj)
    *(.text._ZN13VisionManager8RayTestsEi)
    *(.text._ZN14UnitController14UpdateLowLevelEf)
    *(.text.R0FarTerrainLate)
    *(.text.R0Phase)
    *(.text.Stage2NowMs)
    *(.text._ZN11PathManager6UpdateEf)
    *(.text._ZN10AILowLevel6UpdateEf)
    *(.text._ZN9Navigator6UpdateEf)
    *(.text._ZNK14UnitController9SendEventEPN2AI9EventInfoE)
    *(.text._ZN10PathFinder14UpdatePathFindEv)
    *(.text._ZN10PathFinder11sExpandNodeEPNS_8PathNodeERK10PblVector3i)
    *(.text._ZN22EntityBuildingAnimated6UpdateEf)
    *(.text._ZN14EntityBuilding6UpdateEf)
    *(.text._ZN7R0Front20DrawIndexedPrimitiveE17_D3DPRIMITIVETYPEijjjj)
    *(.text._ZN12WeaponCannon6UpdateEf)
    *(.text._ZN6Weapon6UpdateEf)
    *(.text._ZN10PathFinder26TestTrivialStraightLineHitERK10PblVector3S2_PK10GameObject)
    *(.text._ZN7R0Front13DrawPrimitiveE17_D3DPRIMITIVETYPEjj)
    *(.text._ZN14PropObjectMesh6RenderEPK9RedCamerafj)
    *(.text._ZN15GameSoundEngine9DeferCallEPFvPvES0_)
    *(.text._ZN14ZephyrSkeletonILi64EE29BuildWorldMatricesRecurseDownEc)
    *(.text.__ieee754_acosf)
    *(.text._ZN15ParticleEmitter15RenderAsEmitterEf)
    *(.text._ZN21ParticleEmitterObject6UpdateEf)
    *(.text._ZN15ParticleEmitter6UpdateEf)
    *(.text._ZN21ParticleEmitterObject7Render_Ehfj)
    *(.text._ZN15ParticleEmitter6RenderEf)
    *(.text._ZNK16ParticleGeometry6RenderER8Particleb)
    *(.text._ZN14ParticleSystem18FlushParticleCacheEv)
    *(.text._ZNK15ParticleSpawner13SetupParticleER8ParticleRK9PblMatrixjifRK10PblVector3S7_fS7_fb)
    *(.text._ZNK15ParticleSpawner18SetupLocalParticleER8ParticleR9PblRandomi)
    *(.text._ZN14ParticleSystem18SetupParticleCacheEj12RedBlendModefi)
    *(.text._ZNK17pcInterfaceShader12Render_Prog1EPK10RenderItemj)
    *(.text._ZN11EntityHover6RenderEhfj)
    *(.text._ZN16ZephyrPoseStaticILi32EE3SetERK13ZephyrPoseDynILi32EEb)
    *(.text._ZNK13ZephyrPoseDynILi32EE17GetJointTransformER15ZephyrTransformt)
    *(.text._ZNK13ZephyrPoseDynILi32EE17GetJointTransformER15ZephyrTransformtf)
    *(.text._Z11InterpolateRK13PblQuaternionS1_f)
    *(.text._ZN16ZephyrPoseStaticILi32EE5BlendERK13ZephyrPoseDynILi32EEf)
    *(.text._ZN7RedPose21ConvertFromZephyrPoseILi32EEEjRK16ZephyrPoseStaticIXT_EE)
    *(.text._ZNK13CollisionMesh11_GetTriHitsERK10PblVector3fS2_S2_R17PolyListContainerILi100EEP13EntitySoldier)
    *(.text._ZNK13CollisionMesh12__GetTriHitsERK10PblVector3fS2_S2_P17CollisionTreeNodeRK13CollisionAABBR17PolyListContainerILi100EEP18CollisionMeshCache)
    *(.text._ZN16CollisionManager16UpdateRestrictedER7PblListI15CollisionObjectEi)
    *(.text._ZN10Restrictor16RestrictMovementER10PblVector3)
    *(.text._ZN20TriggerRegionManager6UpdateEf)
    *(.text._ZN14ZephyrSkeletonILi64EE29BuildWorldMatricesRecurseDownEcR12PblBitVectorILi64EE)
    *(.text._ZN3HUD10ElementMap6UpdateEf.part.0)
    *(.text._ZN3HUD10ElementMap17UpdateTargetIconsEPK12Controllable)
    *(.text._ZNK3HUD10ElementMap18CalcFireIndicationERN13TargetManager6TargetEf)
    *(.text._ZNK3HUD10ElementMap14IsInRadarRangeEPK12ControllableRN13TargetManager6TargetERK10PblVector3f)
    *(.text._ZNK17CollisionBodyMesh16ReceiveCollisionERK9PblMatrixRK18CollisionPrimitiveP15CollisionObjectS2_S7_P10Restrictor)
    *(.text._ZNK18CollisionPrimitive17InitMeshCollisionERK9PblMatrixPK13CollisionMeshS2_P15CollisionObjectRP18CollisionMeshCache)
    *(.text.main)
    *(.text._Z11GameWinMainP11HINSTANCE__S0_Pci)
    *(.text._ZN9GameState6UpdateEv)
    *(.text.Stage2SndVM)
    *(.text._ZN13CollisionUtil14RayHitCylinderERK10PblVector3S2_fRK9PblMatrixffPS0_)
    *(.text._ZL6GlInitv.part.0)
    *(.text._ZL8R0InitRTv.part.0)
    *(.text.glTexImage2D)
    *(.text._ZN13CollisionUtil24GetClosestPointInPolygonER10PblVector3iPKS0_S1_f)
    *(.text._ZN5Music9UpdateAllEf)
    *(.text._ZN15ReticuleDisplay6UpdateEf)
    *(.text._ZN14OrdnanceBullet6UpdateEf)
    *(.text._ZN5Aimer6UpdateEf)
    *(.text._ZN6AIUtil8DumbDownEPK10GameObjectfP5AimerRK10PblVector3)
    *(.text._ZNK5Aimer9SetupPoseERK9PblMatrixR7RedPoseb)
    *(.text._ZN9Character6UpdateEf)
    *(.text._ZN11PlayerStats20AddTimePlayedAsClassEPK11EntityClassf)
    *(.text._ZN13EntitySoldier14UpdateIndirectEf)
    *(.text._ZN6Weapon7SetSkipEb)
    *(.text._ZNK18CollisionPrimitive14CollideTerrainERK9PblMatrixR10PblVector3RfS4_)
    *(.text._ZN10RedTerrain21GetInterpolatedNormalEff)
    *(.text._ZN10RedTerrain13GetHoleHeightEff)
    *(.text._ZN3Snd5Sound4PlayEb)
    *(.text._ZN14ZephyrSkeletonILi32EE27BuildWorldMatricesRecurseUpEc)
    *(.text._ZN7R0Front14SetPixelShaderEP21IDirect3DPixelShader9)
    *(.text._ZN17TerrainRenderable6RenderEi)
    *(.text._ZN8RedLight16GetLightingStateERK6PblBoxibbb)
    *(.text._ZN8RedLight16GetLightingStateEb)
    *(.text._ZN14ZephyrSkeletonILi32EE27BuildWorldMatricesRecurseUpEcR12PblBitVectorILi32EE)
    *(.text._ZN14RedSceneCamera5SetupEPK9RedCameraff)
    *(.text._ZN11R0PadDevice14GetDeviceStateEmPv)
    *(.text._ZN14pcRedPrimitiveC1E17_D3DPRIMITIVETYPEjjjjP17pcRedVertexBufferjP16pcRedIndexBuffer)
    *(.text._ZN13EntitySoldier17CollisionCallbackEPK15CollisionResultP15CollisionObjectP10Restrictor)
    *(.text._ZN13EntitySoldier11SetPositionERK10PblVector3)
    *(.text._ZN10Restrictor16RestrictMovementERK10PblVector3Rf)
    *(.text._ZN6AIUtil24CalculateHeadingControlsEPK12ControllablefRK23ControllableDestinationRK19ControllableHeadingfPffS9_b)
    *(.text._ZN6AIUtilL22sCalculateTurnControlsEPK12ControllablefRK10PblVector3fPffS6_b)
    *(.text._ZN10EntityTrap6UpdateEf)
    *(.text._ZN10RedTerrain21GetInterpolatedHeightEff)
    *(.text._ZN15LensFlareEffect6RenderEi)
    *(.text._ZN17pcRedVertexBuffer6CreateEjjbb)
    *(.text._ZN16CollisionManager6RayHitERK10PblVector3S2_RP15CollisionObjectPS0_PPK10GameObjectiib)
    *(.text._ZN14pcRedPrimitive6CreateE17_D3DPRIMITIVETYPEjjjjP17pcRedVertexBufferjP16pcRedIndexBuffer)
    *(.text._ZN17pcRedVertexFormat6CreateEjj)
    *(.text._ZN9RedCamera32UpdateMatrixAndFrustumDependentsEv)
    *(.text._ZN22NavigatorGraphFollower11UpdateStateEf)
    *(.text._ZN12PathFollower6UpdateEf)
    *(.text._ZN12PathFollower24UpdateControllableMovingEv)
    *(.text._ZNK12PathFollower17TestBarriersAheadEv)
    *(.text._ZN10PathFinder26TestTrivialStraightLineHitERK10PblVector3S2_fiPKPK8Obstacleib)
    *(.text._ZN11RedRenderer28internalUpdateSceneConstantsEv)
    *(.text._ZN16PlayerController6UpdateEf)
    *(.text._ZN16CollisionManager17GetObjectsInRangeERK10PblVector3fPP10GameObjectiPKS3_i)
    *(.text._ZN16CollisionManager19I_GetObjectsInRangeERK10PblVector3fPP10GameObjectiPKS3_i)
    *(.text._ZN10Controller22UpdateTargetBubbleSizeEf)
    *(.text._ZNK10Controller20_GetTargetBubbleSizeEv)
    *(.text._ZN16PlayerController18CheckForAutoFollowEf)
    *(.text._ZN14ReserveManager28GetReservationCountForObjectEPK10GameObjecti11ReserveType)
    *(.text._ZN14FLInputManager6UpdateEf)
    *(.text._ZN19RawControllerInputs10ReadLatestEf)
    *(.text._ZN19RawControllerInputs20StandardInputProcessEv)
    *(.text._ZN9GUIInputs7ProcessEv)
    *(.text._Z12lua_gettableP9lua_Statei)
    *(.text._Z13luaV_gettableP9lua_StatePK11lua_TObjectPS1_i)
    *(.text._ZN9LeafPatch6RenderEhfj)
    *(.text._ZN13EntitySoldier6RenderEhfj)
    *(.text._ZN16PblHashTableCode5_FindEPKjij)
    *(.text._ZN15SoldierAnimator9SetupPoseER7RedPose)
    *(.text._ZN15SoldierAnimator45ApplyProceduralAnimationAndBuildWorldMatricesEf)
    *(.text._ZN15SoldierAnimator23UpdateMovementAnimationEfPK10ZephyrAnimf)
    *(.text._ZN16ZephyrPoseStaticILi32EE3SetERK13ZephyrPoseDynILi32EERK12PblBitVectorILi32EEb)
    *(.text._ZN16ZephyrPoseStaticILi32EE5BlendERK13ZephyrPoseDynILi32EERK12PblBitVectorILi32EEf)
    *(.text._ZN20RedDropShadowManager9AddShadowEjRK10PblVector3S2_S2_ffff)
    *(.text._ZN7RedPose21ConvertFromZephyrPoseILi32EEEjRK14ZephyrSkeletonIXT_EE)
    *(.text._ZN3Snd5Sound4PlayEPNS_8Source3DEPKNS0_10PropertiesEPFvPNS_12VoiceVirtualEPvES8_b)
    *(.text._ZN3Snd8Source3D24DetermineClosestListenerEv)
    *(.text._ZN3Snd11SourceI3DL26UpdateEPKNS_12ListenerBaseEPK10PblVector3fbPb)
    *(.text._ZN3Snd12VoiceVirtual17CalculatePriorityEb)
    *(.text._ZN11CommandPost6UpdateEf)
    *(.text._ZN16CollisionManager18GetObjectsInRegionERK9RedRegionPP10GameObjectiPKS3_i)
    *(.text._ZN16CollisionManager20I_GetObjectsInRegionERK9RedRegionPP10GameObjectiPKS3_i)
    *(.text._ZN16CollisionManager9I_RayTestERK10PblVector3S2_fPPK10GameObjectii)
    *(.text._ZN19RedParticleRenderer9RenderAllEv)
    *(.text._ZN19RedParticleRenderer20AddParticleToBuffersEPvPt)
    *(.text._ZN7PblMath3SinEf)
    *(.text._ZN19RedParticleRenderer16R0ChooseOutlinesERjS0_)
    *(.text._ZN13EntitySoldier6UpdateEf)
    *(.text.D3DXVec3Normalize)
    *(.text._ZN21GameSoundControllable4PlayEPK9GameSoundPK10PblVector3S5_b)
    *(.text._ZN13EntitySoldier24UpdateBoardVsChangeClassEv)
    *(.text._ZN13EntitySoldier16UpdateBuffTimersEf)
    *(.text._ZN13EntitySoldier4MoveEfffff)
    *(.text._ZN16CollisionManager6RayHitERK10PblVector3S2_fRP15CollisionObjectPS0_PPK10GameObjectiib)
    *(.text._ZN16CollisionManager8I_RayHitERK10PblVector3S2_fRP15CollisionObjectPS0_PPK10GameObjectiiPib)
    *(.text._ZN21GameSoundControllable6UpdateEPK9GameSoundPK10PblVector3S5_)
    *(.text._ZN11UnitCmdInfoC1E21UnitControllerCommand9PblHandleI10GameObjectERK10PblVector3S3_)
    *(.text._ZN14UnitController9SendEventEPN2AI9EventInfoE)
    *(.text._ZN13VisionManager10VisionTestEP14UnitControllerP10GameObject)
    *(.text._ZN5Chunk6RenderEhfj)
    *(.text._ZN13EntitySoldier19PostCollisionUpdateEf)
    *(.text._ZN3HUD11ElementText11EventNumberERKNS_5EventEPv)
    *(.text._ZNK15LightBeamEffect15RenderLightBeamEPK9LightBeamj)
    *(.text._ZN14pcRedPrimitive6CreateE17_D3DPRIMITIVETYPEjjjjb)
    *(.text._ZN14pcRedPrimitiveC1E17_D3DPRIMITIVETYPEjjjjb)
    *(.text._ZNK31pcPerPixelDiffuseLightingShader12Render_Prog1EPK10RenderItemj)
    *(.text.snprintf)
    *(.text._svfprintf_r)
    *(.text._dtoa_r)
    *(.text.__d2b)
    *(.text._ZN12EntityWalker6UpdateEf)
    *(.text._ZN12EntityWalker11UpdateStateEfffRff)
    *(.text._ZN13EntitySoldier20UpdateWeaponAndAimerEf.part.0)
    *(.text._ZN11EntityHover14UpdateIndirectEf)
    *(.text._ZN14PowerupStation6UpdateEf)
    *(.text._ZN11EntityHover6UpdateEf)
    *(.text._ZN11EntityHover4MoveEffffRb)
    *(.text._ZN11ChaseCamera11SetupCameraEP9RedCameraf)
    *(.text._ZN13LockOnManager19SetupNearestTargetsEP12ControllableP10GameObjectjjfj)
    *(.text._ZN3HUD10GameEvents18UpdateWeaponEventsEPK9RedCameraPK9CharacterPK10GameObjectPK12ControllableSC_RNS0_12PlayerEventsERNS0_12WeaponEventsERNS0_10PlayerDataERNS0_10WeaponDataEj)
    *libm.a:*(.text .text.*)
    *libc.a:*memcpy*.o(.text .text.*) *libc.a:*memcmp.o(.text .text.*) *libc.a:*memset*.o(.text .text.*) *libc.a:*memmove*.o(.text .text.*)
    *(.text._ZN3Snd15StreamResampler9GetPacketEj)
    *(.text._ZN3Snd15StreamResampler14CompletePacketEv)
    *(.text._ZN3Snd21StreamIMAADPCMDecoder6UpdateEv)
    *(.text._ZN3Snd21StreamIMAADPCMDecoder30DecodeImaAdpcmFrameInterleavedEPKhPs)
    *(.text._ZN3Snd21StreamIMAADPCMDecoder19DecodeImaAdpcmFrameEPKhPs)
    *(.text._ZN3Snd21StreamIMAADPCMDecoder20DecodeImaAdpcmSampleEhss)
    *(.text._ZN3Snd19StreamPacketIOHeavy12UpdateOffsetEj)
    *(.text._ZNK3Snd19StreamPacketIOHeavy11GetDataLeftEj)
    *(.text._ZN3Snd18StreamPacketIOLite12UpdateOffsetEjj)
    *(.text._ZNK3Snd19StreamPacketIOHeavy13GetPacketSizeEv)
    *(.text._ZN3Snd18StreamSourceMemory6UpdateEv)
    *(.text._ZN3Snd11StreamMixer6UpdateEv)
    *(.text._ZN3Snd11StreamMixer6UpdateEv.part.0)
    *(.text.__udivsi3)
    *(.text._ZN3Snd11StreamMixer19ConnectionGetPacketEj)
    *(.text._ZNK3Snd20StreamNodeSinkNInput19ConnectionGetPacketEj)
    *(.text._ZN3Snd14StreamPacketIO5FlushEv)
    *(.text._ZN3Snd14StreamPacketIO12UpdateOffsetEjj)
    *(.text._ZNK3Snd14StreamPacketIO9GetPacketEv)
    *(.text._ZNK3Snd15SourceTransport19GetCurrentPlayStateEv)
    *(.text._ZN3Snd20StreamSourceProducer14PacketCompleteEPNS_12StreamPacketEjjbbj)
    *(.text._ZN3Snd14StreamPacketIO9SetPacketEPNS_12StreamPacketE)
    *(.text._ZN3Snd20StreamSourceProducer13GetReadPacketEv)
    *(.text._ZNK3Snd14StreamPacketIO11GetDataLeftEj)
    *(.text._ZNK3Snd14StreamPacketIO7GetDataEv)
    *(.text._ZN3Snd12ThreadUpdate13UpdateObjectsEPv)
    *(.text._ZN3Snd18StreamSourceMemory9GetPacketEjb)
    *(.text._ZN3Snd20StreamSourceProducer9GetPacketEj)
    *(.text._ZN3Snd18StreamSourceMemory6UpdateEv.part.0)
    *(.text._ZN3Snd18StreamSourceMemory9GetPacketEj)
    *(.text._ZN3Snd16DSBufferRenderer12UpdateObjectEv)
    *(.text._ZN3Snd16DSBufferRenderer9WriteDataEPvjNS_15SourceTransport9PlayStateE)
    *(.text._ZNK3Snd15SourceTransport21QueryDesiredPlayStateEv)
    *(.text._ZNK3Snd9QueueBase4PeekEjPKvtt)
    *(.text._ZN3Snd10StreamNode10SetStarvedEb)
    *(.text._ZN3Snd16DSBufferRenderer12QueuePacketsEv)
    *(.text._ZN12_GLOBAL__N_112FakeDSBuffer6UnlockEPvmS1_m)
    *(.text.WaitForSingleObject)
    *(.text._ZN12_GLOBAL__N_112FakeDSBuffer9GetStatusEPm)
    *(.text.__udivmoddi4)
    *(.text._ZN12_GLOBAL__N_112FakeDSBuffer18GetCurrentPositionEPmS1_)
    *(.text.unlikely .text.*_unlikely .text.unlikely.*)
    *(.text.exit .text.exit.*)
    *(.text.startup .text.startup.*)
    *(.text.hot .text.hot.*)
    *(SORT(.text.sorted.*))
    *(.text .stub .text.* .gnu.linkonce.t.*)
    *(.gnu.warning)
    *(.glue_7t) *(.glue_7) *(.vfp11_veneer) *(.v4_bx)
  }
  .fini           :
  {
    KEEP (*(SORT_NONE(.fini)))
  }
  PROVIDE (__etext = .);
  PROVIDE (_etext = .);
  PROVIDE (etext = .);
  .rodata         : { *(.rodata .rodata.* .gnu.linkonce.r.*) }
  .rodata1        : { *(.rodata1) }
  .ARM.extab   : { *(.ARM.extab* .gnu.linkonce.armextab.*) }
  .ARM.exidx   :
    {
      PROVIDE_HIDDEN (__exidx_start = .);
      *(.ARM.exidx* .gnu.linkonce.armexidx.*)
      PROVIDE_HIDDEN (__exidx_end = .);
    }
  .eh_frame_hdr   : { *(.eh_frame_hdr) *(.eh_frame_entry .eh_frame_entry.*) }
  .eh_frame       : ONLY_IF_RO { KEEP (*(.eh_frame)) *(.eh_frame.*) }
  .sframe         : ONLY_IF_RO { KEEP (*(.sframe)) *(.sframe.*) }
  .gcc_except_table   : ONLY_IF_RO { *(.gcc_except_table .gcc_except_table.*) }
  .gnu_extab   : ONLY_IF_RO { *(.gnu_extab*) }
  .exception_ranges   : ONLY_IF_RO { *(.exception_ranges*) }
  .note.build-id :      { *(.note.build-id) }
  .note.GNU-stack :     { *(.note.GNU-stack) }
  .note.gnu.property :  { *(.note.gnu.property) }
  .note.ABI-tag :       { *(.note.ABI-tag) }
  .note.package :       { *(.note.package) }
  .note.dlopen :        { *(.note.dlopen) }
  .note.netbsd.ident :  { *(.note.netbsd.ident) }
  .note.openbsd.ident : { *(.note.openbsd.ident) }
  . = DATA_SEGMENT_ALIGN (0x10000, 0x10000);
  . += DEFINED(__sce_headroom) ? __sce_headroom : 0;
  . = ALIGN(0x10000);
  .eh_frame       : ONLY_IF_RW { KEEP (*(.eh_frame)) *(.eh_frame.*) }
  .sframe         : ONLY_IF_RW { KEEP (*(.sframe)) *(.sframe.*) }
  .gnu_extab      : ONLY_IF_RW { *(.gnu_extab) }
  .gcc_except_table   : ONLY_IF_RW { *(.gcc_except_table .gcc_except_table.*) }
  .exception_ranges   : ONLY_IF_RW { *(.exception_ranges*) }
  .tdata	  :
   {
     PROVIDE_HIDDEN (__tdata_start = .);
     *(.tdata .tdata.* .gnu.linkonce.td.*)
   }
  .tbss		  : { *(.tbss .tbss.* .gnu.linkonce.tb.*) *(.tcommon) }
  .preinit_array    :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  }
  .init_array    :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
    KEEP (*(.init_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .ctors))
    PROVIDE_HIDDEN (__init_array_end = .);
  }
  .fini_array    :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
    KEEP (*(.fini_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .dtors))
    PROVIDE_HIDDEN (__fini_array_end = .);
  }
  .ctors          :
  {
    KEEP (*crtbegin.o(.ctors))
    KEEP (*crtbegin?.o(.ctors))
    KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .ctors))
    KEEP (*(SORT(.ctors.*)))
    KEEP (*(.ctors))
  }
  .dtors          :
  {
    KEEP (*crtbegin.o(.dtors))
    KEEP (*crtbegin?.o(.dtors))
    KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .dtors))
    KEEP (*(SORT(.dtors.*)))
    KEEP (*(.dtors))
  }
  .jcr            : { KEEP (*(.jcr)) }
  .data.rel.ro : { *(.data.rel.ro.local* .gnu.linkonce.d.rel.ro.local.*) *(.data.rel.ro .data.rel.ro.* .gnu.linkonce.d.rel.ro.*) }
  .dynamic        : { *(.dynamic) }
  . = DATA_SEGMENT_RELRO_END (0, .);
  .got            : { *(.got.plt) *(.igot.plt) *(.got) *(.igot) }
  .data           :
  {
    __data_start = .;
    *(.data .data.* .gnu.linkonce.d.*)
    SORT(CONSTRUCTORS)
  }
  .data1          : { *(.data1) }
  _edata = .;
  PROVIDE (edata = .);
  .persistent   : ALIGN(32 / 8)
  {
    PROVIDE (__persistent_start = .);
    *(.persistent .persistent.* .gnu.linkonce.p.*)
      . = ALIGN(32 / 8);
    PROVIDE (__persistent_end = .);
  }
  . = ALIGN(ALIGNOF(NEXT_SECTION));
  __bss_start = .;
  __bss_start__ = .;
  .bss            :
  {
    *(.dynbss)
    *(.bss .bss.* .gnu.linkonce.b.*)
    *(COMMON)
      . = ALIGN(. != 0 ? 32 / 8 : 1);
  }
  _bss_end__ = .; __bss_end__ = .;
  .noinit   (NOLOAD) : ALIGN(32 / 8)
  {
    PROVIDE (__noinit_start = .);
    *(.noinit .noinit.* .gnu.linkonce.n.*)
      . = ALIGN(32 / 8);
    PROVIDE (__noinit_end = .);
  }
    . = ALIGN(32 / 8);
  . = SEGMENT_START("ldata-segment", .);
  . = ALIGN(32 / 8);
  __end__ = .;
  _end = .;
  PROVIDE (end = .);
  . = DATA_SEGMENT_END (.);
  .stack         0x80000 :
  {
    _stack = .;
    *(.stack)
  }
  .stab          0 : { *(.stab) }
  .stabstr       0 : { *(.stabstr) }
  .stab.excl     0 : { *(.stab.excl) }
  .stab.exclstr  0 : { *(.stab.exclstr) }
  .stab.index    0 : { *(.stab.index) }
  .stab.indexstr 0 : { *(.stab.indexstr) }
  .comment 0 (INFO) : { *(.comment); LINKER_VERSION; }
  .gnu.build.attributes : { *(.gnu.build.attributes .gnu.build.attributes.*) }
  .debug          0 : { *(.debug) }
  .line           0 : { *(.line) }
  .debug_srcinfo  0 : { *(.debug_srcinfo) }
  .debug_sfnames  0 : { *(.debug_sfnames) }
  .debug_aranges  0 : { *(.debug_aranges) }
  .debug_pubnames 0 : { *(.debug_pubnames) }
  .debug_info     0 : { *(.debug_info .gnu.linkonce.wi.*) }
  .debug_abbrev   0 : { *(.debug_abbrev) }
  .debug_line     0 : { *(.debug_line .debug_line.* .debug_line_end) }
  .debug_frame    0 : { *(.debug_frame) }
  .debug_str      0 : { *(.debug_str) }
  .debug_loc      0 : { *(.debug_loc) }
  .debug_macinfo  0 : { *(.debug_macinfo) }
  .debug_weaknames 0 : { *(.debug_weaknames) }
  .debug_funcnames 0 : { *(.debug_funcnames) }
  .debug_typenames 0 : { *(.debug_typenames) }
  .debug_varnames  0 : { *(.debug_varnames) }
  .debug_pubtypes 0 : { *(.debug_pubtypes) }
  .debug_ranges   0 : { *(.debug_ranges) }
  .debug_addr     0 : { *(.debug_addr) }
  .debug_line_str 0 : { *(.debug_line_str) }
  .debug_loclists 0 : { *(.debug_loclists) }
  .debug_macro    0 : { *(.debug_macro) }
  .debug_names    0 : { *(.debug_names) }
  .debug_rnglists 0 : { *(.debug_rnglists) }
  .debug_str_offsets 0 : { *(.debug_str_offsets) }
  .debug_sup      0 : { *(.debug_sup) }
  .ARM.attributes 0 : { KEEP (*(.ARM.attributes)) KEEP (*(.gnu.attributes)) }
  .note.gnu.arm.ident 0 : { KEEP (*(.note.gnu.arm.ident)) }
  /DISCARD/ : { *(.note.GNU-stack) *(.gnu_debuglink) *(.gnu.lto_*) *(.gnu_object_only) }
}

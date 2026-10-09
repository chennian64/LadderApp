using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.NWLEditor;

[Serializable]
public class NWLToolBoxItem : IToolBoxItem
{
	public static readonly NWLToolBoxItem Network = new NWLToolBoxItem(Strings.NWLNetworkTool_Description, Strings.NWLNetworkTool_Name, bEnabled: true, bIsBox: false, Icons.NWLInsertNetworkSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem Assignment = new NWLToolBoxItem(Strings.NWLAssignTool_Description, Strings.NWLAssignTool_Name, bEnabled: true, bIsBox: false, Icons.NWLAssignSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem Jump = new NWLToolBoxItem(Strings.NWLJumpTool_Description, Strings.NWLJumpTool_Name, bEnabled: true, bIsBox: false, Icons.NWLJumpSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem Return = new NWLToolBoxItem(Strings.NWLReturnTool_Description, Strings.NWLReturnTool_Name, bEnabled: true, bIsBox: false, Icons.NWLReturnSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem Input = new NWLToolBoxItem(Strings.NWLInputTool_Description, Strings.NWLInputTool_Name, bEnabled: true, bIsBox: false, Icons.NWLInsertInputSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem EmptyBox = new NWLToolBoxItem(Strings.NWLEmptyBoxTool_Description, Strings.NWLEmptyBoxTool_Name, bEnabled: true, bIsBox: true, Icons.NWLBoxEmptySmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem EmptyBoxEnEno = new NWLToolBoxItem(Strings.NWLEmptyBoxEnEnoTool_Description, Strings.NWLEmptyBoxEnEnoTool_Name, bEnabled: true, bIsBox: true, Icons.NWLBoxEmptyEnEnoSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem Branch = new NWLToolBoxItem(Strings.NWLBranchTool_Description, Strings.NWLBranchTool_Name, bEnabled: true, bIsBox: false, Icons.NWLBranchSmall, NWLToolBoxCategory.General);

	public static readonly NWLToolBoxItem And2 = new NWLToolBoxItem(Strings.NWLAnd2Tool_Description, Strings.NWLAnd2Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLAnd2Small, NWLToolBoxCategory.BooleanOperators);

	public static readonly NWLToolBoxItem And3 = new NWLToolBoxItem(Strings.NWLAnd3Tool_Description, Strings.NWLAnd3Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLAnd3Small, NWLToolBoxCategory.BooleanOperators);

	public static readonly NWLToolBoxItem Or2 = new NWLToolBoxItem(Strings.NWLOr2Tool_Description, Strings.NWLOr2Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLOr2Small, NWLToolBoxCategory.BooleanOperators);

	public static readonly NWLToolBoxItem Or3 = new NWLToolBoxItem(Strings.NWLOr3Tool_Description, Strings.NWLOr3Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLOr3Small, NWLToolBoxCategory.BooleanOperators);

	public static readonly NWLToolBoxItem Xor2 = new NWLToolBoxItem(Strings.NWLXor2Tool_Description, Strings.NWLXor2Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLXor2Small, NWLToolBoxCategory.BooleanOperators);

	public static readonly NWLToolBoxItem Add2 = new NWLToolBoxItem(Strings.NWLAdd2Tool_Description, Strings.NWLAdd2Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLAdd2Small, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Add3 = new NWLToolBoxItem(Strings.NWLAdd3Tool_Description, Strings.NWLAdd3Tool_Name, bEnabled: true, bIsBox: true, Icons.NWLAdd3Small, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Sub = new NWLToolBoxItem(Strings.NWLSubTool_Description, Strings.NWLSubTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSubSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Mul = new NWLToolBoxItem(Strings.NWLMulTool_Description, Strings.NWLMulTool_Name, bEnabled: true, bIsBox: true, Icons.NWLMulSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Div = new NWLToolBoxItem(Strings.NWLDivTool_Description, Strings.NWLDivTool_Name, bEnabled: true, bIsBox: true, Icons.NWLDivSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Eq = new NWLToolBoxItem(Strings.NWLEqTool_Description, Strings.NWLEqTool_Name, bEnabled: true, bIsBox: true, Icons.NWLEqSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Ne = new NWLToolBoxItem(Strings.NWLNeTool_Description, Strings.NWLNeTool_Name, bEnabled: true, bIsBox: true, Icons.NWLNeSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Lt = new NWLToolBoxItem(Strings.NWLLtTool_Description, Strings.NWLLtTool_Name, bEnabled: true, bIsBox: true, Icons.NWLLtSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Le = new NWLToolBoxItem(Strings.NWLLeTool_Description, Strings.NWLLeTool_Name, bEnabled: true, bIsBox: true, Icons.NWLLeSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Gt = new NWLToolBoxItem(Strings.NWLGtTool_Description, Strings.NWLGtTool_Name, bEnabled: true, bIsBox: true, Icons.NWLGtSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Ge = new NWLToolBoxItem(Strings.NWLGeTool_Description, Strings.NWLGeTool_Name, bEnabled: true, bIsBox: true, Icons.NWLGeSmall, NWLToolBoxCategory.MathOperators);

	public static readonly NWLToolBoxItem Sel = new NWLToolBoxItem(Strings.NWLSelTool_Description, Strings.NWLSelTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSelSmall, NWLToolBoxCategory.OtherOperators);

	public static readonly NWLToolBoxItem Mux = new NWLToolBoxItem(Strings.NWLMuxTool_Description, Strings.NWLMuxTool_Name, bEnabled: true, bIsBox: true, Icons.NWLMuxSmall, NWLToolBoxCategory.OtherOperators);

	public static readonly NWLToolBoxItem Limit = new NWLToolBoxItem(Strings.NWLLimitTool_Description, Strings.NWLLimitTool_Name, bEnabled: true, bIsBox: true, Icons.NWLLimitSmall, NWLToolBoxCategory.OtherOperators);

	public static readonly NWLToolBoxItem ConversionBox = new NWLToolBoxItem(Strings.NWLConversionBoxTool_Description, Strings.NWLConversionBoxTool_Name, bEnabled: true, bIsBox: true, Icons.NWLBoxConversionSmall, NWLToolBoxCategory.OtherOperators);

	public static readonly NWLToolBoxItem Rtrig = new NWLToolBoxItem(Strings.NWLRtrigTool_Description, Strings.NWLRtrigTool_Name, bEnabled: true, bIsBox: true, Icons.NWLRtrigSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Ftrig = new NWLToolBoxItem(Strings.NWLFtrigTool_Description, Strings.NWLFtrigTool_Name, bEnabled: true, bIsBox: true, Icons.NWLFtrigSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Rs = new NWLToolBoxItem(Strings.NWLRsTool_Description, Strings.NWLRsTool_Name, bEnabled: true, bIsBox: true, Icons.NWLRsSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Sr = new NWLToolBoxItem(Strings.NWLSrTool_Description, Strings.NWLSrTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSrSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Ton = new NWLToolBoxItem(Strings.NWLTonTool_Description, Strings.NWLTonTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTonSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Tof = new NWLToolBoxItem(Strings.NWLTofTool_Description, Strings.NWLTofTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTofSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Ctu = new NWLToolBoxItem(Strings.NWLCtuTool_Description, Strings.NWLCtuTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtuSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Ctd = new NWLToolBoxItem(Strings.NWLCtdTool_Description, Strings.NWLCtdTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtdSmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem Move = new NWLToolBoxItem(Strings.NWLMoveTool_Description, Strings.NWLMoveTool_Name, bEnabled: true, bIsBox: true, Icons.NWLMoveSmall, NWLToolBoxCategory.OtherOperators);

	public static readonly NWLToolBoxItem LDNetwork = new NWLToolBoxItem(Strings.NWLNetworkTool_Description, Strings.NWLNetworkTool_Name, bEnabled: true, bIsBox: false, Icons.NWLInsertNetworkSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem Contact = new NWLToolBoxItem(Strings.NWLContactTool_Description, Strings.NWLContactTool_Name, bEnabled: true, bIsBox: false, Icons.NWLContactSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem ContactNegated = new NWLToolBoxItem(Strings.NWLContactNegatedTool_Description, Strings.NWLContactNegatedTool_Name, bEnabled: true, bIsBox: false, Icons.NWLContactNegatedSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem ContactParallel = new NWLToolBoxItem(Strings.NWLContactParallelTool_Description, Strings.NWLContactParallelTool_Name, bEnabled: true, bIsBox: false, Icons.NWLContactParallelBelowSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem ContactParallelNegated = new NWLToolBoxItem(Strings.NWLContactParallelNegatedTool_Description, Strings.NWLContactParallelNegatedTool_Name, bEnabled: true, bIsBox: false, Icons.NWLContactParallelNegatedSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem Coil = new NWLToolBoxItem(Strings.NWLCoilTool_Description, Strings.NWLCoilTool_Name, bEnabled: true, bIsBox: false, Icons.NWLCoilSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem CoilSet = new NWLToolBoxItem(Strings.NWLCoilSetTool_Description, Strings.NWLCoilSetTool_Name, bEnabled: true, bIsBox: false, Icons.NWLCoilSetSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem CoilReset = new NWLToolBoxItem(Strings.NWLCoilResetTool_Description, Strings.NWLCoilResetTool_Name, bEnabled: true, bIsBox: false, Icons.NWLCoilResetSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDTon = new NWLToolBoxItem(Strings.NWLTonTool_Description, Strings.NWLTonTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTonSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDTof = new NWLToolBoxItem(Strings.NWLTofTool_Description, Strings.NWLTofTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTofSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDCtu = new NWLToolBoxItem(Strings.NWLCtuTool_Description, Strings.NWLCtuTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtuSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDCtd = new NWLToolBoxItem(Strings.NWLCtdTool_Description, Strings.NWLCtdTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtdSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDMove = new NWLToolBoxItem(Strings.NWLMoveTool_Description, Strings.NWLMoveTool_Name, bEnabled: true, bIsBox: true, Icons.NWLMoveSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDJump = new NWLToolBoxItem(Strings.NWLJumpTool_Description, Strings.NWLJumpTool_Name, bEnabled: true, bIsBox: false, Icons.NWLJumpSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDReturn = new NWLToolBoxItem(Strings.NWLReturnTool_Description, Strings.NWLReturnTool_Name, bEnabled: true, bIsBox: false, Icons.NWLReturnSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDBranch = new NWLToolBoxItem(Strings.NWLBranchTool_Description, Strings.NWLBranchTool_Name, bEnabled: true, bIsBox: false, Icons.NWLBranchSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem LDBranchPoint = new NWLToolBoxItem(Strings.NWLBranchPointTool_Description, Strings.NWLBranchPointTool_Name, bEnabled: true, bIsBox: false, Icons.NWLBranchPointSmall, NWLToolBoxCategory.LadderElements);

	public static readonly NWLToolBoxItem Execute = new NWLToolBoxItem(Strings.InsertExecuteBox_Description, Strings.InsertExecuteBox_Name, bEnabled: true, bIsBox: true, Icons.NWLBoxExecute, NWLToolBoxCategory.General);

	[SuppressMessage("AP.Naming", "AvoidReservedWords", Justification = "// CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem Not = new NWLToolBoxItem(Strings.NWLNotTool_Description, Strings.NWLNotTool_Name, bEnabled: true, bIsBox: true, Icons.NWLNotSmall, NWLToolBoxCategory.BooleanOperators);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_Antivalent = new NWLToolBoxItem(Strings.NWLSF_AntivalentTool_Description, Strings.NWLSF_AntivalentTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem SF_EDM = new NWLToolBoxItem(Strings.NWLSF_EDMTool_Description, Strings.NWLSF_EDMTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_EmergencyStop = new NWLToolBoxItem(Strings.NWLSF_EmergencyStopTool_Description, Strings.NWLSF_EmergencyStopTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_EnableSwitch = new NWLToolBoxItem(Strings.NWLSF_EnableSwitchTool_Description, Strings.NWLSF_EnableSwitchTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_Equivalent = new NWLToolBoxItem(Strings.NWLSF_EquivalentTool_Description, Strings.NWLSF_EquivalentTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem SF_ESPE = new NWLToolBoxItem(Strings.NWLSF_ESPETool_Description, Strings.NWLSF_ESPETool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_GuardLocking = new NWLToolBoxItem(Strings.NWLSF_GuardLockingTool_Description, Strings.NWLSF_GuardLockingTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_GuardMonitoring = new NWLToolBoxItem(Strings.NWLSF_GuardMonitoringTool_Description, Strings.NWLSF_GuardMonitoringTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_ModeSelector = new NWLToolBoxItem(Strings.NWLSF_ModeSelectorTool_Description, Strings.NWLSF_ModeSelectorTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_MutingPar = new NWLToolBoxItem(Strings.NWLSF_MutingParTool_Description, Strings.NWLSF_MutingParTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_MutingPar_2Sensor = new NWLToolBoxItem(Strings.NWLSF_MutingPar_2SensorTool_Description, Strings.NWLSF_MutingPar_2SensorTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_MutingSeq = new NWLToolBoxItem(Strings.NWLSF_MutingSeqTool_Description, Strings.NWLSF_MutingSeqTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_OutControl = new NWLToolBoxItem(Strings.NWLSF_OutControlTool_Description, Strings.NWLSF_OutControlTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_SafetyRequest = new NWLToolBoxItem(Strings.NWLSF_SafetyRequestTool_Description, Strings.NWLSF_SafetyRequestTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_TestableSafetySensor = new NWLToolBoxItem(Strings.NWLSF_TestableSafetySensorTool_Description, Strings.NWLSF_TestableSafetySensorTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_TwoHandControlTypeII = new NWLToolBoxItem(Strings.NWLSF_TwoHandControlTypeIITool_Description, Strings.NWLSF_TwoHandControlTypeIITool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly NWLToolBoxItem SF_TwoHandControlTypeIII = new NWLToolBoxItem(Strings.NWLSF_TwoHandControlTypeIIITool_Description, Strings.NWLSF_TwoHandControlTypeIIITool_Name, bEnabled: true, bIsBox: true, Icons.NWLSafetySmall, NWLToolBoxCategory.FunctionBlocks);

	public static readonly NWLToolBoxItem SF_RS = new NWLToolBoxItem(Strings.NWLSF_RSTool_Description, Strings.NWLSF_RSTool_Name, bEnabled: true, bIsBox: true, Icons.NWLRsSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_SR = new NWLToolBoxItem(Strings.NWLSF_SRTool_Description, Strings.NWLSF_SRTool_Name, bEnabled: true, bIsBox: true, Icons.NWLSrSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_CTD = new NWLToolBoxItem(Strings.NWLSF_CTDTool_Description, Strings.NWLSF_CTDTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtdSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_CTUD = new NWLToolBoxItem(Strings.NWLSF_CTUDTool_Description, Strings.NWLSF_CTUDTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtudSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_CTU = new NWLToolBoxItem(Strings.NWLSF_CTUTool_Description, Strings.NWLSF_CTUTool_Name, bEnabled: true, bIsBox: true, Icons.NWLCtuSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_TOF = new NWLToolBoxItem(Strings.NWLSF_TOFTool_Description, Strings.NWLSF_TOFTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTofSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_TON = new NWLToolBoxItem(Strings.NWLSF_TONTool_Description, Strings.NWLSF_TONTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTofSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_TP = new NWLToolBoxItem(Strings.NWLSF_TPTool_Description, Strings.NWLSF_TPTool_Name, bEnabled: true, bIsBox: true, Icons.NWLTpSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_F_TRIG = new NWLToolBoxItem(Strings.NWLSF_F_TRIGTool_Description, Strings.NWLSF_F_TRIGTool_Name, bEnabled: true, bIsBox: true, Icons.NWLFtrigSmall, NWLToolBoxCategory.StandardFBs);

	public static readonly NWLToolBoxItem SF_R_TRIG = new NWLToolBoxItem(Strings.NWLSF_R_TRIGTool_Description, Strings.NWLSF_R_TRIGTool_Name, bEnabled: true, bIsBox: true, Icons.NWLRtrigSmall, NWLToolBoxCategory.StandardFBs);

	private string _stDescription;

	private string _stName;

	private bool _bEnabled;

	private bool _bIsBox;

	private NWLToolBoxCategory _category;

	private Icon _smallIcon;

	public Icon LargeIcon => SmallIcon;

	public string Description => _stDescription;

	public string Name => _stName;

	public bool Draggable => true;

	public bool Enabled
	{
		get
		{
			//IL_0013: Unknown result type (might be due to invalid IL or missing references)
			//IL_0019: Invalid comparison between Unknown and I4
			//IL_0029: Unknown result type (might be due to invalid IL or missing references)
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_0037: Invalid comparison between Unknown and I4
			NWLEditor nWLEditorInFront = Common.NWLEditorInFront;
			if (nWLEditorInFront == null)
			{
				return false;
			}
			if (!Ad.IsSafetyEditor && (((int)nWLEditorInFront.View == 1 && Category != NWLToolBoxCategory.LadderElements) || (int)nWLEditorInFront.View == 0 || ((int)nWLEditorInFront.View == 2 && this == Network)))
			{
				return _bEnabled;
			}
			try
			{
				if (nWLEditorInFront.Adapter.IsSafetyBasicPOUObject)
				{
					if (Category == NWLToolBoxCategory.FunctionBlocks || (Category.Text == NWLToolBoxCategory.FunctionBlocks.Text && Category.Description == NWLToolBoxCategory.FunctionBlocks.Description))
					{
						return true;
					}
					if (Category == NWLToolBoxCategory.MathOperators || (Category.Text == NWLToolBoxCategory.MathOperators.Text && Category.Description == NWLToolBoxCategory.MathOperators.Description))
					{
						return false;
					}
					if (Category == NWLToolBoxCategory.General || (Category.Text == NWLToolBoxCategory.General.Text && Category.Description == NWLToolBoxCategory.General.Description))
					{
						if (_stName == Strings.NWLReturnTool_Name || _stName == Strings.NWLJumpTool_Name)
						{
							return false;
						}
						return true;
					}
					if (Category == NWLToolBoxCategory.StandardFBs || (Category.Text == NWLToolBoxCategory.StandardFBs.Text && Category.Description == NWLToolBoxCategory.StandardFBs.Description))
					{
						if (_stName != Strings.NWLSF_F_TRIGTool_Name && _stName != Strings.NWLSF_R_TRIGTool_Name && _stName != Strings.NWLSF_RSTool_Name && _stName != Strings.NWLSF_SRTool_Name)
						{
							return true;
						}
						return false;
					}
					if (_stName == Strings.NWLAnd2Tool_Name || _stName == Strings.NWLAnd3Tool_Name || _stName == Strings.NWLOr2Tool_Name || _stName == Strings.NWLOr3Tool_Name)
					{
						return true;
					}
					return false;
				}
			}
			catch
			{
			}
			return _bEnabled;
		}
	}

	public bool IsBox => _bIsBox;

	public Icon SmallIcon => _smallIcon;

	public IToolBoxCategory Category => (IToolBoxCategory)(object)_category;

	public NWLToolBoxItem(string stDescription, string stName, bool bEnabled, bool bIsBox, Icon smallIcon, NWLToolBoxCategory category)
	{
		_stDescription = stDescription;
		_stName = stName;
		_bEnabled = bEnabled;
		_bIsBox = bIsBox;
		_smallIcon = smallIcon;
		_category = category;
	}

	public NWLToolBoxItem(string stDescription, string stName, Icon smallIcon, NWLToolBoxCategory category)
	{
		_stDescription = stDescription;
		_stName = stName;
		_bEnabled = true;
		_bIsBox = true;
		_smallIcon = smallIcon;
		_category = category;
	}

	public override bool Equals(object obj)
	{
		if (!(obj is NWLToolBoxItem nWLToolBoxItem))
		{
			return false;
		}
		if (nWLToolBoxItem._stName == _stName)
		{
			return nWLToolBoxItem._category.Text == _category.Text;
		}
		return false;
	}

	public override int GetHashCode()
	{
		return _stName.GetHashCode() ^ _category.Text.GetHashCode();
	}
}

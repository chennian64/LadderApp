using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{FEEE3291-FC4A-4055-B9B9-C248CC08B59C}")]
[StorageVersion("3.4.3.0")]
internal sealed class AlarmGroupLanguageModelData : GenericObject2
{
	[DefaultSerialization("FbInstanceGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInstanceGuid = Guid.NewGuid();

	[DefaultSerialization("IsDeactivatedGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodIsDeactivatedGuid = Guid.NewGuid();

	[DefaultSerialization("AlarmgroupIsDeactivatedGuid")]
	[StorageVersion("3.5.1.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodIsDeactivatedGuid_GE_3_5_1_0 = Guid.NewGuid();

	[DefaultSerialization("GetAlarms")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetAlarmsGuid = Guid.NewGuid();

	[DefaultSerialization("GetEvents")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetEventsGuid = Guid.NewGuid();

	[DefaultSerialization("ExprEvaluatorGuid ")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbExprEvaluatorGuid = Guid.NewGuid();

	[DefaultSerialization("ChangeEvaluatorGuid ")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbChangeEvaluatorGuid = Guid.NewGuid();

	[DefaultSerialization("IsTrueGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodIsTrueGuid = Guid.NewGuid();

	[DefaultSerialization("DeactivatorGuid ")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbDeactivatorGuid = Guid.NewGuid();

	[DefaultSerialization("HasChangedGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodHasChangedGuid = Guid.NewGuid();

	[DefaultSerialization("IsDeactivatedGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodDeactivatorIsDeactivatedGuid = Guid.NewGuid();

	[DefaultSerialization("DeactivatorIsDeactivatedGuid")]
	[StorageVersion("3.5.1.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodDeactivatorIsDeactivatedGuid_GE_3_5_1_0 = Guid.NewGuid();

	[DefaultSerialization("SetActiveAlarmGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodSetActiveAlarmGuid = Guid.NewGuid();

	[DefaultSerialization("SetActiveAlarmCountGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodSetActiveAlarmCountGuid = Guid.NewGuid();

	[DefaultSerialization("GetValueProviderGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetValueProviderGuid = Guid.NewGuid();

	[DefaultSerialization("GetTextListNameGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetTextListNameGuid = Guid.NewGuid();

	[DefaultSerialization("ValueProviderGuid ")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbValueProviderGuid = Guid.NewGuid();

	[DefaultSerialization("GetValueGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetValueGuid = Guid.NewGuid();

	[DefaultSerialization("RaiseEventGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodRaiseEventGuid = Guid.NewGuid();

	[DefaultSerialization("GetNameGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetNameGuid = Guid.NewGuid();

	[DefaultSerialization("GetInternalIDGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetInternalIDGuid = Guid.NewGuid();

	[DefaultSerialization("GetStringIDGuid")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetStringIDGuid = Guid.NewGuid();

	[DefaultSerialization("AlarmIDEnumGuid")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _alarmIDEnumGuid = Guid.NewGuid();

	[DefaultSerialization("FB_InitGuid")]
	[StorageVersion("3.5.6.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_InitGuid = Guid.NewGuid();

	[DefaultSerialization("FB_ReinitGuid")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_ReinitGuid = Guid.NewGuid();

	[DefaultSerialization("InhibitOnlineChangeGuid")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInhibitOnlineChangeGuid = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod0")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetTextIDGuid = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod1")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetStringID2Guid = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod2")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod2 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod3")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod3 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod4")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod4 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod5")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod5 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod6")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod6 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod7")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod7 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod8")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod8 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod9")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod9 = Guid.NewGuid();

	[DefaultSerialization("GuidReservedPouMethod10")]
	[StorageVersion("3.5.8.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _guidReservedPouMethod10 = Guid.NewGuid();

	internal Guid FbInstanceGuid => _fbInstanceGuid;

	[Obsolete("Do not use! Replaced by MethodIsDeactivatedGuid_GE_3_5_1_0")]
	internal Guid MethodIsDeactivatedGuid_LT_3_5_1_0 => _methodIsDeactivatedGuid;

	internal Guid MethodIsDeactivatedGuid_GE_3_5_1_0 => _methodIsDeactivatedGuid_GE_3_5_1_0;

	internal Guid MethodGetAlarmsGuid => _methodGetAlarmsGuid;

	internal Guid MethodGetEventsGuid => _methodGetEventsGuid;

	internal Guid ExpressionEvaluatorGuid => _fbExprEvaluatorGuid;

	internal Guid MethodIsTrueGuid => _methodIsTrueGuid;

	internal Guid ChangeEvaluatorGuid => _fbChangeEvaluatorGuid;

	internal Guid MethodHasChangedGuid => _methodHasChangedGuid;

	internal Guid DeactivatorGuid => _fbDeactivatorGuid;

	[Obsolete("Do not use! Replaced by DeactivatorMethodIsDeactivatedGuid_GE_3_5_1_0")]
	internal Guid DeactivatorMethodIsDeactivatedGuid_LT_3_5_1_0 => _methodDeactivatorIsDeactivatedGuid;

	internal Guid DeactivatorMethodIsDeactivatedGuid_GE_3_5_1_0 => _methodDeactivatorIsDeactivatedGuid_GE_3_5_1_0;

	internal Guid MethodSetActiveAlarmGuid => _methodSetActiveAlarmGuid;

	internal Guid MethodSetActiveAlarmCountGuid => _methodSetActiveAlarmCountGuid;

	internal Guid MethodGetValueProviderGuid => _methodGetValueProviderGuid;

	internal Guid MethodGetTextListNameGuid => _methodGetTextListNameGuid;

	internal Guid ValueProviderGuid => _fbValueProviderGuid;

	internal Guid MethodGetValueGuid => _methodGetValueGuid;

	internal Guid MethodRaiseEventGuid => _methodRaiseEventGuid;

	internal Guid MethodGetNameGuid => _methodGetNameGuid;

	internal Guid MethodGetInternalIDGuid => _methodGetInternalIDGuid;

	internal Guid MethodGetStringIDGuid => _methodGetStringIDGuid;

	internal Guid AlarmIDEnumGuid => _alarmIDEnumGuid;

	internal Guid MethodFB_InitGuid => _methodFB_InitGuid;

	internal Guid MethodFB_ReinitGuid => _methodFB_ReinitGuid;

	internal Guid InhibitOnlineChangeGuid => _fbInhibitOnlineChangeGuid;

	internal Guid MethodGetTextIDGuid => _methodGetTextIDGuid;

	internal Guid MethodGetStringID2Guid => _methodGetStringID2Guid;
}

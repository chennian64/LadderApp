using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{344C2697-6E18-4110-A787-2FC23F140AE6}")]
[StorageVersion("3.4.3.0")]
internal sealed class StateGraphAckRepAck : GenericObject2, IAlarmStateGraph
{
	private static readonly AlarmState[] STATES = (AlarmState[])(object)new AlarmState[4]
	{
		default(AlarmState),
		(AlarmState)2,
		(AlarmState)3,
		(AlarmState)4
	};

	private static readonly AlarmStateTransition[] TRANSITIONS = (AlarmStateTransition[])(object)new AlarmStateTransition[4]
	{
		(AlarmStateTransition)1,
		(AlarmStateTransition)2,
		(AlarmStateTransition)4,
		(AlarmStateTransition)3
	};

	public AlarmState[] States => STATES;

	public AlarmStateTransition[] Transitions => TRANSITIONS;
}

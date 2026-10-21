using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{F8AB02B9-E5A3-4361-89ED-28BF5F94F252}")]
[StorageVersion("3.4.3.0")]
internal sealed class StateGraphAckRep : GenericObject2, IAlarmStateGraph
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

using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{3DBD0936-4DD5-4744-B633-2B80B612A773}")]
[StorageVersion("3.4.3.0")]
internal sealed class StateGraphRepAck : GenericObject2, IAlarmStateGraph
{
	private static readonly AlarmState[] STATES = (AlarmState[])(object)new AlarmState[3]
	{
		default(AlarmState),
		(AlarmState)2,
		(AlarmState)3
	};

	private static readonly AlarmStateTransition[] TRANSITIONS = (AlarmStateTransition[])(object)new AlarmStateTransition[3]
	{
		(AlarmStateTransition)1,
		(AlarmStateTransition)2,
		(AlarmStateTransition)4
	};

	public AlarmState[] States => STATES;

	public AlarmStateTransition[] Transitions => TRANSITIONS;
}

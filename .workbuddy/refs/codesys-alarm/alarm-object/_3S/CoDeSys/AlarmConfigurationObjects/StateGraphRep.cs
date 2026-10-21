using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{94098865-3C75-4692-A632-89D78E96D150}")]
[StorageVersion("3.4.3.0")]
internal sealed class StateGraphRep : GenericObject2, IAlarmStateGraph
{
	private static readonly AlarmState[] STATES = (AlarmState[])(object)new AlarmState[2]
	{
		default(AlarmState),
		(AlarmState)2
	};

	private static readonly AlarmStateTransition[] TRANSITIONS = (AlarmStateTransition[])(object)new AlarmStateTransition[2]
	{
		(AlarmStateTransition)1,
		(AlarmStateTransition)2
	};

	public AlarmState[] States => STATES;

	public AlarmStateTransition[] Transitions => TRANSITIONS;
}

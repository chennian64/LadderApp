using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{9A525753-9044-4495-96C0-D18F11279AE1}")]
internal sealed class AlarmNotifiableFactory : IAlarmNotifiableFactory
{
	public IAlarmNotifiable[] SupportedInstances => (IAlarmNotifiable[])(object)new IAlarmNotifiable[3]
	{
		new VariableNotifiable(),
		new ExecuteNotifiable(),
		new CallNotifiable()
	};
}

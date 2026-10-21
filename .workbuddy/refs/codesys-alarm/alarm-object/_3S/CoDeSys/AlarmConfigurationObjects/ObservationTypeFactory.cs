using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{BD753D0C-3C05-4556-B207-52F8328ABD82}")]
internal sealed class ObservationTypeFactory : IObservationTypeFactory
{
	public IObservationType[] SupportedInstances => (IObservationType[])(object)new IObservationType[7]
	{
		new DigitalObservation(),
		new UpperLimitObservation(),
		new LowerLimitObservation(),
		new OutOfAreaObservation(),
		new ForbiddenAreaObservation(),
		new ChangeObservation(),
		new EventObservation()
	};
}

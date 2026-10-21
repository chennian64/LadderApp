using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.FileLimits;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.NotificationActions;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.ObservationTypes;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;

internal sealed class TreeBuilderFactory
{
	private static TreeBuilderFactory s_Instance;

	internal static TreeBuilderFactory Instance
	{
		get
		{
			if (s_Instance == null)
			{
				s_Instance = new TreeBuilderFactory();
			}
			return s_Instance;
		}
	}

	private TreeBuilderFactory()
	{
	}

	internal ITreeBuilder CreateInstance(IObservationType observationType)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Expected I4, but got Unknown
		ITreeBuilder result = null;
		ObservationType type = observationType.Type;
		switch ((int)type)
		{
		case 0:
			result = new DigitalObservationTreeBuilder(observationType);
			break;
		case 1:
			result = new UpperLimitObservationTreeBuilder(observationType);
			break;
		case 2:
			result = new LowerLimitObservationTreeBuilder(observationType);
			break;
		case 3:
		case 4:
			result = new AreaObservationTreeBuilder(observationType);
			break;
		case 5:
			result = new ChangeObservationTreeBuilder(observationType);
			break;
		}
		return result;
	}

	internal ITreeBuilder CreateInstance(IFileLimit fileLimit)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Expected I4, but got Unknown
		ITreeBuilder result = null;
		FileLimit type = fileLimit.Type;
		switch ((int)type)
		{
		case 0:
			result = new NoLimitFileLimitTreeBuilder(fileLimit);
			break;
		case 1:
			result = new CountRecordsFileLimitTreeBuilder(fileLimit);
			break;
		case 2:
			result = new MaxStorageSizeFileLimitTreeBuilder(fileLimit);
			break;
		}
		return result;
	}

	internal ITreeBuilder CreateInstance(IAlarmNotifiable alarmNotifiable)
	{
		ITreeBuilder result = null;
		if (alarmNotifiable is IVariableNotifiable)
		{
			result = new VariableNotifiableTreeBuilder(alarmNotifiable);
		}
		else if (alarmNotifiable is ICallNotifiable)
		{
			result = new CallNotifiableTreeBuilder(alarmNotifiable);
		}
		else if (alarmNotifiable is IExecuteNotifiable)
		{
			result = new ExecuteNotifiableTreeBuilder(alarmNotifiable);
		}
		return result;
	}
}

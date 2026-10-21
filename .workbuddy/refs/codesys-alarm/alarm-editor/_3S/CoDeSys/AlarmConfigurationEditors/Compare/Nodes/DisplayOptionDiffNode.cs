using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class DisplayOptionDiffNode : TitledDiffNode
{
	private IDisplayOptions _displayOptions;

	private AlarmState _alarmState;

	internal IDisplayOptions DisplayOptions => _displayOptions;

	internal AlarmState AlarmState => _alarmState;

	internal DisplayOptionDiffNode(AlarmState alarmState, IDisplayOptions displayOptions)
		: base(string.Format(Strings.CompareDisplayOptionsState_Text, Utils.GetAlarmStateName(alarmState)), null)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		_displayOptions = displayOptions;
		_alarmState = alarmState;
	}
}

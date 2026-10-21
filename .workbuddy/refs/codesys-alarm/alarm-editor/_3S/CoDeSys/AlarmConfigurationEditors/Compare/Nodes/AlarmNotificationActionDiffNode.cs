using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmNotificationActionDiffNode : TitledDiffNode
{
	private int _iIndex;

	private IAlarmNotificationAction _alarmNotificationAction;

	internal IAlarmNotificationAction AlarmNotificationAction => _alarmNotificationAction;

	public override int VirtualIndex
	{
		get
		{
			return _iIndex;
		}
		set
		{
			_iIndex = value;
		}
	}

	internal AlarmNotificationActionDiffNode(int iIndex, IAlarmNotificationAction alarmNotificationAction)
		: base(string.Format(Strings.CompareAlarmClassNotificationAction_Text, iIndex + 1), null)
	{
		_iIndex = iIndex;
		_alarmNotificationAction = alarmNotificationAction;
	}
}

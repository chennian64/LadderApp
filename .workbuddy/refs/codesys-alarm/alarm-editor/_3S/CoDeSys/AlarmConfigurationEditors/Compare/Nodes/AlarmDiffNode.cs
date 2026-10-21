using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmDiffNode : TitledDiffNode
{
	private int _iIndex;

	private IAlarm _alarm;

	internal IAlarm Alarm => _alarm;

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

	internal AlarmDiffNode(int iIndex, IAlarm alarm)
		: base(string.Format(Strings.CompareAlarm_Text, iIndex + 1), Utils.GetIcon("AlarmSmall"))
	{
		_iIndex = iIndex;
		_alarm = alarm;
	}
}

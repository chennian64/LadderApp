using System.Drawing;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

public interface IAlarmClassAdapter
{
	string Name { get; }

	bool Available { get; }

	Icon Icon { get; }
}

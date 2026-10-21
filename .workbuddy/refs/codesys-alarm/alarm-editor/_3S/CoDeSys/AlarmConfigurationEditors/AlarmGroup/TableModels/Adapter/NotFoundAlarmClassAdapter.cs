using System.Drawing;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Adapter;

internal sealed class NotFoundAlarmClassAdapter : IAlarmClassAdapter
{
	public string Name => Strings.NoFound_Text;

	public bool Available => false;

	public Icon Icon => null;
}

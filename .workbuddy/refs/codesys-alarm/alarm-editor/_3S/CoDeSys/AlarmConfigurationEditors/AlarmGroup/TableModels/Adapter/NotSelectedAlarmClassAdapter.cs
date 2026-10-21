using System.Drawing;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Adapter;

internal sealed class NotSelectedAlarmClassAdapter : IAlarmClassAdapter
{
	public string Name => Strings.PleaseSelect_Text;

	public bool Available => false;

	public Icon Icon => null;
}

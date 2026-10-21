using System.Drawing;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Adapter;

internal sealed class NotAvailableAlarmClassAdapter : IAlarmClassAdapter
{
	public string Name => Strings.NotAvailable_Text;

	public bool Available => false;

	public Icon Icon => null;
}

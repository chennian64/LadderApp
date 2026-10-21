using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;

[TypeGuid("{8BF6B74B-91BE-43C7-9C61-6A2344B7DD0B}")]
internal sealed class ExportMessageCategory : IMessageCategory
{
	internal static readonly IMessageCategory Singleton = (IMessageCategory)(object)new ExportMessageCategory();

	public Icon Icon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmSmall.ico");

	public string Text => Strings.ExportMessageCategory;

	private ExportMessageCategory()
	{
	}
}

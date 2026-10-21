using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.Messages;

[TypeGuid("{049DCCAC-0942-4BEC-B29E-5E3296717BAD}")]
internal sealed class ImportMessageCategory : IMessageCategory
{
	internal static readonly IMessageCategory Singleton = (IMessageCategory)(object)new ImportMessageCategory();

	public Icon Icon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmSmall.ico");

	public string Text => Strings.ImportMessageCategory;

	private ImportMessageCategory()
	{
	}
}

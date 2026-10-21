using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{41DB65B7-AAA7-484F-BB34-E7631996A6BB}")]
internal class AlarmManagementMessageCategory : IMessageCategory
{
	private static AlarmManagementMessageCategory s_singleton = new AlarmManagementMessageCategory();

	internal static IMessageCategory Singleton => (IMessageCategory)(object)s_singleton;

	public string Text => Strings.AlarmManagement;

	public Icon Icon => null;
}

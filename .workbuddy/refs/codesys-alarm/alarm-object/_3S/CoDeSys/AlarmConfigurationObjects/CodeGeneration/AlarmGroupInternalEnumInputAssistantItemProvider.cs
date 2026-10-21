using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{0D8627CB-D7F3-46D3-B633-AB5D4B0C47E6}")]
internal sealed class AlarmGroupInternalEnumInputAssistantItemProvider : IGeneratedCodeInputAssistantItemProvider
{
	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmConfigurationSmall.ico");

	public string Provider => Strings.AlarmConfigurationProvider;

	public string GetHtmlDocumentation(string stItem)
	{
		return "<html>\r\n<body>\r\n<font face='Tahoma, Arial' size='-1'>\r\n" + Strings.AlarmGroupInternalEnumInputAssistantItemProviderHtmlDocu_Text + "<br><br>\r\n</font>\r\n</body>\r\n</html>\r\n";
	}

	public Icon GetEmbeddedItemIcon(string stItem, string stParentItem)
	{
		return APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmGroupSmall.ico");
	}

	public string GetEmbeddedItemHtmlDocumentation(string stItem, string stParentItem)
	{
		string result = null;
		if (stItem.StartsWith("ID_"))
		{
			string arg = stItem.Substring(3);
			result = string.Format("<html><body><font face='Tahoma, Arial' size='-1'>" + Strings.AlarmGroupInternalEnumInputAssistantEmbeddedItemProviderHtmlDocu_Text + "</font></body></html>", arg);
		}
		return result;
	}
}

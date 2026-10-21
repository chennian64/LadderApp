using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{43FE0B64-671E-4699-A719-A163A9383E89}")]
internal sealed class AlarmEnumInputAssistantItemProvider : IGeneratedCodeInputAssistantItemProvider
{
	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmGroupSmall.ico");

	public string Provider => Strings.AlarmConfigurationProvider;

	public string GetHtmlDocumentation(string stItem)
	{
		string result = null;
		string alarmGroupName = GetAlarmGroupName(stItem);
		if (!string.IsNullOrEmpty(alarmGroupName))
		{
			result = string.Format("<html>\r\n<body>\r\n<font face='Tahoma, Arial' size='-1'>\r\n" + Strings.AlarmEnumInputAssistantItemProviderHtmlDocu_Text + "<br><br>\r\n</font>\r\n<span style=\"font-family: monospace;\">AlarmManager.g_AlarmHandler.RaiseEvent<br><br>\r\n</span>\r\n\r\n<font face='Tahoma, Arial' size='-1'>\r\n" + Strings.CommonAlarmEnumInputAssistantItemProviderHtmlDocu_Text + "<br><br>\r\n</font>\r\n</body>\r\n</html>\r\n", alarmGroupName);
		}
		return result;
	}

	public Icon GetEmbeddedItemIcon(string stItem, string stParentItem)
	{
		return APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmSmall.ico");
	}

	public string GetEmbeddedItemHtmlDocumentation(string stItem, string stParentItem)
	{
		string result = null;
		string alarmGroupName = GetAlarmGroupName(stParentItem);
		if (stItem.StartsWith("ID_") && !string.IsNullOrEmpty(alarmGroupName))
		{
			string arg = stItem.Substring(3);
			result = string.Format("<html><body><font face='Tahoma, Arial' size='-1'>" + Strings.AlarmEnumInputAssistantEmbeddedItemProviderHtmlDocu_Text + "</font></body></html>", arg, alarmGroupName);
		}
		return result;
	}

	private string GetAlarmGroupName(string stEnumName)
	{
		string text = "Alm_";
		string text2 = "_Alarm_IDs";
		string result = null;
		if (stEnumName.StartsWith(text) && stEnumName.EndsWith(text2))
		{
			result = stEnumName.Substring(text.Length, stEnumName.Length - text.Length - text2.Length);
		}
		return result;
	}
}

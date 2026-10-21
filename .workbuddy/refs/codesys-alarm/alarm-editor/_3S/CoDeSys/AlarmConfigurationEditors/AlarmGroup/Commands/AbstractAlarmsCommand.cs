using System.IO;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal abstract class AbstractAlarmsCommand : AbstractContextMenuCommand
{
	protected static readonly string DELIMITER = ";";

	protected const int COUNT_COLUMNS_DETAIL_SECTION = 6;

	protected static readonly string ERROR_TOKEN = "!!ERROR!!";

	private static readonly string SUB_KEY = "{51E3DCF5-DF6D-4AE7-B171-5320AA685771}";

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	protected bool IsSyntacticallyValidPath(string stFilePath)
	{
		bool flag = false;
		if (stFilePath == null || string.Empty == stFilePath.Trim() || -1 != stFilePath.IndexOfAny(Path.GetInvalidPathChars()))
		{
			return false;
		}
		try
		{
			Path.GetExtension(stFilePath);
			Path.GetFileName(stFilePath);
			Path.GetDirectoryName(stFilePath);
			return true;
		}
		catch
		{
			return false;
		}
	}

	protected static string GetLastFilePath(string stKey)
	{
		if (OptionKey.HasValue(stKey, typeof(string)))
		{
			return (string)OptionKey[stKey];
		}
		return string.Empty;
	}

	protected static void SetLastFilePath(string stKey, string stValue)
	{
		OptionKey[stKey] = stValue;
	}
}

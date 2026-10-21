using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal static class OptionsHelper
{
	private const string SUB_KEY = "{246001F4-279D-43AC-B241-948EB31120E1}";

	private const string UNICODE_STRINGS = "UnicodeStrings";

	internal static bool UseUnicodeStrings
	{
		get
		{
			bool result = false;
			if (OptionKeyProject.HasValue("UnicodeStrings", typeof(bool)))
			{
				result = (bool)OptionKeyProject["UnicodeStrings"];
			}
			return result;
		}
	}

	private static IOptionKey OptionKeyProject => APEnvironment.OptionStorage.GetRootKey((OptionRoot)0).CreateSubKey("{246001F4-279D-43AC-B241-948EB31120E1}");
}

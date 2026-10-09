using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class OptionsHelperEmbeddedActions
{
	private static readonly string LANGUAGE = "Language";

	private static readonly string SUB_KEY = "{48028425-E3F6-4a59-A820-FD01AF5444C2}";

	private static readonly string SUB_KEY_POU = "{91F4EF55-61BF-4caf-982C-521337499789}";

	public static string Language
	{
		get
		{
			if (OptionKey.HasValue(LANGUAGE, typeof(string)))
			{
				return (string)OptionKey[LANGUAGE];
			}
			if (OptionKeyPOU.HasValue(LANGUAGE, typeof(string)))
			{
				return (string)OptionKeyPOU[LANGUAGE];
			}
			return string.Empty;
		}
		set
		{
			OptionKey[LANGUAGE] = value;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	private static IOptionKey OptionKeyPOU => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY_POU);
}

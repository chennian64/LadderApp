using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class WatchOptionsHelper
{
	private static readonly string DISPLAY_MODE = "DisplayMode";

	public static readonly string SUB_KEY = "{EFD5A0D8-B437-41b2-87B6-1D745A74AD55}";

	public static readonly int DISPLAYMODE_BINARY = 0;

	public static readonly int DISPLAYMODE_DECIMAL = 1;

	public static readonly int DISPLAYMODE_HEXADECIMAL = 2;

	public static int DisplayMode
	{
		get
		{
			if (OptionKey.HasValue(DISPLAY_MODE, typeof(int)))
			{
				return (int)OptionKey[DISPLAY_MODE];
			}
			return 1;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)5).CreateSubKey(SUB_KEY);
}

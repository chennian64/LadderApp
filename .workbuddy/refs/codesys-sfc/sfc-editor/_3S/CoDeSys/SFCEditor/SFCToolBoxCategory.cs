using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCToolBoxCategory : IToolBoxCategory
{
	internal static readonly SFCToolBoxCategory Singleton = new SFCToolBoxCategory();

	public string Description => Strings.GetString("SFCToolBoxCategory_Description");

	public string Text => Strings.GetString("SFCToolBoxCategory_Name");
}

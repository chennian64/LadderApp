using _3S.CoDeSys.ToolBox;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCToolBoxCategory : IToolBoxCategory
{
	internal static readonly CFCToolBoxCategory Singleton = new CFCToolBoxCategory();

	public string Description => Strings.CFCToolBoxCategory_Description;

	public string Text => Strings.CFCToolBoxCategory_Name;
}

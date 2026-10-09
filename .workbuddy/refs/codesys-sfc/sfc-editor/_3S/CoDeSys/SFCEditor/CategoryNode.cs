namespace _3S.CoDeSys.SFCEditor;

internal class CategoryNode : AbstractShowPropertyNode
{
	public override bool IsCategory => true;

	public CategoryNode(ShowPropertiesTreeModel model, AbstractShowPropertyNode parent, string stDisplayName)
		: base(model, parent, stDisplayName)
	{
	}
}

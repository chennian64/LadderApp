namespace Inovance.InoPro.InoControls.Collections;

public class SelectedTreeTableViewNodeCollection : TreeTableViewNodeCollection
{
	public override bool IsReadOnly => true;

	internal void AddSelection(TreeTableViewNode node)
	{
		_list.Add(node);
	}
}

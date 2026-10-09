using System;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCObject;

public class FlagsTreeModel : AbstractTreeTableModel
{
	public const int COLIDX_USE = 0;

	public const int COLIDX_VARIABLE = 1;

	public const int COLIDX_DECLARE = 2;

	public const int COLIDX_DESCRIPTION = 3;

	private FlagsProvider _provider;

	public FlagsProvider Provider => _provider;

	public FlagsTreeModel(FlagsProvider provider)
	{
		_provider = provider;
		base.UnderlyingModel.AddColumn(Strings.GetString("Flags.Column.Use"), HorizontalAlignment.Left, CheckBoxTreeTableViewRenderer.CheckBox, CheckBoxTreeTableViewEditor.CheckBox, bEditable: true);
		base.UnderlyingModel.AddColumn(Strings.GetString("Flags.Column.Variable"), HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.GetString("Flags.Column.Declare"), HorizontalAlignment.Left, CheckBoxTreeTableViewRenderer.CheckBox, CheckBoxTreeTableViewEditor.CheckBox, bEditable: true);
		base.UnderlyingModel.AddColumn(Strings.GetString("Flags.Column.Description"), HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		Refill(provider);
	}

	public void RaiseChanged(ITreeTableNode node)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		int nChildIndex = ((node.Parent != null) ? node.Parent.GetIndex(node) : base.UnderlyingModel.Sentinel.GetIndex(node));
		RaiseChanged(new TreeTableModelEventArgs(node, nChildIndex, node));
	}

	public void Invalidate()
	{
		if (base.UnderlyingModel.Sentinel.ChildCount > 0)
		{
			ITreeTableNode child = base.UnderlyingModel.Sentinel.GetChild(0);
			int nChildIndex = ((child.Parent != null) ? child.Parent.GetIndex(child) : base.UnderlyingModel.Sentinel.GetIndex(child));
			RaiseStructureChanged(new TreeTableModelEventArgs(null, nChildIndex, child));
		}
	}

	private void Refill(FlagsProvider provider)
	{
		base.UnderlyingModel.ClearRootNodes();
		for (int i = 0; i < provider.Count; i++)
		{
			FlagNode node = new FlagNode(this, i);
			base.UnderlyingModel.AddRootNode(node);
		}
	}
}

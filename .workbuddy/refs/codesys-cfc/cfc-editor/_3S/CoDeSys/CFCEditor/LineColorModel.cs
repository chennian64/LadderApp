using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class LineColorModel : AbstractTreeTableModel
{
	internal LineColorModel()
	{
		base.UnderlyingModel.AddColumn(Strings.Datatype, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Color, HorizontalAlignment.Left, ColorLabelTreeTableViewRenderer.ColorLabel, new ColorTreeTableViewEditor(bAllowAdditionalColors: true, bAllowEmptyColor: false, bUseColorDialogImmediately: true), bEditable: true);
	}

	internal ITreeTableNode AddType(TypeClass type)
	{
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		for (int i = 0; i < base.UnderlyingModel.Sentinel.ChildCount; i++)
		{
			if (base.UnderlyingModel.Sentinel.GetChild(i) is LineColorTreeTableNode lineColorTreeTableNode && ((object)(TypeClass)(ref type)).Equals((object)lineColorTreeTableNode.Type))
			{
				return lineColorTreeTableNode;
			}
		}
		LineColorTreeTableNode lineColorTreeTableNode2 = new LineColorTreeTableNode(this, type, Color.Black);
		base.UnderlyingModel.AddRootNode(lineColorTreeTableNode2);
		return lineColorTreeTableNode2;
	}

	internal void RemoveNodes(IEnumerable<LineColorTreeTableNode> nodes)
	{
		foreach (LineColorTreeTableNode node in nodes)
		{
			base.UnderlyingModel.RemoveRootNode(node);
		}
	}

	internal void Initialize(IDictionary<TypeClass, Color> definedTypes)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		base.UnderlyingModel.ClearRootNodes();
		if (definedTypes == null)
		{
			return;
		}
		foreach (KeyValuePair<TypeClass, Color> definedType in definedTypes)
		{
			LineColorTreeTableNode node = new LineColorTreeTableNode(this, definedType.Key, definedType.Value);
			base.UnderlyingModel.AddRootNode(node);
		}
	}
}

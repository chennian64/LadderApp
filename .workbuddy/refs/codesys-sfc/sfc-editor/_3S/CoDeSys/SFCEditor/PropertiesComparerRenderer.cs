using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCEditor;

internal class PropertiesComparerRenderer : LabelTreeTableViewRenderer
{
	internal static readonly PropertiesComparerRenderer Singleton = new PropertiesComparerRenderer();

	private PropertiesComparerRenderer()
		: base(bPathEllipses: false)
	{
	}

	protected override Brush GetForeColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Expected I4, but got Unknown
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (node.View == null)
		{
			throw new ArgumentNullException("node.View");
		}
		if (node.View.GetModelNode(node) is AttributeDiffNode attributeDiffNode)
		{
			DiffState diffState = attributeDiffNode.DiffItem.DiffState;
			return (diffState - 1) switch
			{
				3 => new SolidBrush(Color.Red), 
				0 => (nColumnIndex == 1) ? new SolidBrush(Color.Black) : new SolidBrush(Color.Green), 
				1 => (nColumnIndex == 1) ? new SolidBrush(Color.Blue) : new SolidBrush(Color.Black), 
				_ => new SolidBrush(Color.Black), 
			};
		}
		return new SolidBrush(Color.Black);
	}
}

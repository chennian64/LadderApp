using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class GenericTreeTableViewRenderer : ITreeTableViewRenderer
{
	private static GenericTreeTableViewRenderer _control = new GenericTreeTableViewRenderer();

	private static ITreeTableViewRenderer _renderer = LabelTreeTableViewRenderer.NormalString;

	public static GenericTreeTableViewRenderer Control => _control;

	public void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		ITreeTableNode modelNode = view.GetModelNode(node);
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		if (modelNode == null)
		{
			throw new ArgumentException("The node is not associated with a model node.");
		}
		IPropertyItem propertyItem = ((modelNode as PropertyNode) ?? throw new ArgumentException("The model node is no property grid node.")).PropertyItem;
		_renderer = GetRendererFromPropertyItem(propertyItem, nColumnIndex);
		if (_renderer == null)
		{
			_renderer = LabelTreeTableViewRenderer.NormalString;
		}
		_renderer.DrawCell(node, nColumnIndex, g);
	}

	public Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		return node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
	}

	public int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return 100;
	}

	private ITreeTableViewRenderer GetRendererFromPropertyItem(IPropertyItem propertyItem, int nColumnIndex)
	{
		if (nColumnIndex == 0)
		{
			if (propertyItem.Type == PropertyType.CATEGORY)
			{
				return CategoryLabelTreeTableViewRenderer.CategoryString;
			}
			return LabelTreeTableViewRenderer.NormalString;
		}
		if (propertyItem.RendererFactory != null)
		{
			return propertyItem.RendererFactory.CreateTreeTableViewRenderer(propertyItem.RendererGuid);
		}
		return propertyItem.Type switch
		{
			PropertyType.ENUM => new FixedChoiceTreeTableViewRenderer(propertyItem.ObjectWrapper.ArrayListObject), 
			PropertyType.COLOR => ColorLabelTreeTableViewRenderer.ColorLabel, 
			PropertyType.FONT => ColorFontTreeTableViewRenderer.ColorLabel, 
			PropertyType.CATEGORY => CategoryLabelTreeTableViewRenderer.CategoryString, 
			PropertyType.BOOL => CheckBoxTreeTableViewRenderer.CheckBox, 
			_ => LabelTreeTableViewRenderer.NormalString, 
		};
	}

	public string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex)
	{
		return "";
	}
}

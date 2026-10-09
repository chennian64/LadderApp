using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GenericTreeTableViewEditor : ITreeTableViewEditor
{
	private static GenericTreeTableViewEditor _control = new GenericTreeTableViewEditor();

	private static ITreeTableViewEditor _editor = TextBoxTreeTableViewEditor.TextBox;

	public static GenericTreeTableViewEditor Control => _control;

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		IPropertyItem propertyItemFromNode = GetPropertyItemFromNode(node);
		_editor = GetEditorFromPropertyItem(propertyItemFromNode);
		if (_editor == null)
		{
			_editor = TextBoxTreeTableViewEditor.TextBox;
		}
		return _editor.AcceptEdit(node, control);
	}

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		IPropertyItem propertyItemFromNode = GetPropertyItemFromNode(node);
		_editor = GetEditorFromPropertyItem(propertyItemFromNode);
		if (_editor == null)
		{
			_editor = TextBoxTreeTableViewEditor.TextBox;
		}
		return _editor.BeginEdit(node, nColumnIndex, cImmediate, ref bEditComplete);
	}

	private ITreeTableViewEditor GetEditorFromPropertyItem(IPropertyItem propertyItem)
	{
		if (propertyItem.EditorFactory != null)
		{
			return propertyItem.EditorFactory.CreateTreeTableViewEditor(propertyItem.EditorGuid);
		}
		return propertyItem.Type switch
		{
			PropertyType.ENUM => new FixedChoiceTreeTableViewEditor(propertyItem.ObjectWrapper.ArrayListObject), 
			PropertyType.COLOR => ColorTreeTableViewEditor.ColorEditor, 
			PropertyType.FONT => ColorFontTreeTableViewEditor.ColorFontEditor, 
			PropertyType.EXPRESSION => ExpressionTextBoxTreeTableViewEditor.TextBox, 
			PropertyType.BOOL => CheckBoxTreeTableViewEditor.CheckBox, 
			_ => TextBoxTreeTableViewEditor.TextBox, 
		};
	}

	private IPropertyItem GetPropertyItemFromNode(TreeTableViewNode node)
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
		return ((modelNode as PropertyNode) ?? throw new ArgumentException("The model node is no property node.")).PropertyItem;
	}

	public virtual bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		IPropertyItem propertyItemFromNode = GetPropertyItemFromNode(node);
		if (propertyItemFromNode.EditorFactory != null)
		{
			return propertyItemFromNode.EditorFactory.CreateTreeTableViewEditor(propertyItemFromNode.EditorGuid).OneClickEdit(node, nColumnIndex);
		}
		return propertyItemFromNode.Type == PropertyType.BOOL;
	}
}

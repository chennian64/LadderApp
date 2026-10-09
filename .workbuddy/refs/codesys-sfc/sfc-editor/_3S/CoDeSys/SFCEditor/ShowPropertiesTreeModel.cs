using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class ShowPropertiesTreeModel : AbstractTreeTableModel
{
	public const int COLIDX_NAME = 0;

	public const int COLIDX_SHOWVALUE = 1;

	public const int COLIDX_SHOWNAME = 2;

	public ShowPropertiesTreeModel()
	{
		base.UnderlyingModel.AddColumn(Strings.GetString("ShowProperties.Column.Property"), HorizontalAlignment.Left, MyIconLabelTreeTableViewRenderer.NormalString, MyIconTextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.GetString("ShowProperties.Column.Value"), HorizontalAlignment.Left, MyCheckBoxTreeTableViewRenderer.CheckBox, MyCheckBoxTreeTableViewEditor.CheckBox, bEditable: true);
		base.UnderlyingModel.AddColumn(Strings.GetString("ShowProperties.Column.Name"), HorizontalAlignment.Left, MyCheckBoxTreeTableViewRenderer.CheckBox, MyCheckBoxTreeTableViewEditor.CheckBox, bEditable: true);
		Refill();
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

	public void Flush()
	{
		for (int i = 0; i < base.UnderlyingModel.Sentinel.ChildCount; i++)
		{
			if (base.UnderlyingModel.Sentinel.GetChild(i) is AbstractShowPropertyNode abstractShowPropertyNode)
			{
				abstractShowPropertyNode.Flush();
			}
		}
	}

	private void Refill()
	{
		base.UnderlyingModel.ClearRootNodes();
		ISFCElementFactory2 val = APEnvironment.CreateSFCElementFactory();
		IImplementationObject obj = APEnvironment.CreateSFCImplementationObjectFactory().Create();
		ISFCImplementationObject val2 = (ISFCImplementationObject)(object)((obj is ISFCImplementationObject) ? obj : null);
		if (val2 != null)
		{
			ISFCElement[] classElements = val.ClassElements;
			foreach (ISFCElement element in classElements)
			{
				AddNode(element, val, val2);
			}
		}
	}

	private void AddNode(ISFCElement element, ISFCElementFactory2 factory, ISFCImplementationObject impl)
	{
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		ClassNode classNode = new ClassNode(this, null, factory.GetElementClassName(element), factory.GetElementClassKey(element), Bitmap.FromHicon(factory.GetElementClassIcon(element).Handle));
		LDictionary<Guid, AbstractShowPropertyNode> lDictionary = new LDictionary<Guid, AbstractShowPropertyNode>();
		ISFCAttribute[] array = attributes;
		foreach (ISFCAttribute val in array)
		{
			ISFCAttributeDescription attributeDescription = impl.GetAttributeDescription(val.AttributeId);
			if (attributeDescription != null && !attributeDescription.Hidden && (!(attributeDescription is ISFCAttributeDescription2) || ((ISFCAttributeDescription2)((attributeDescription is ISFCAttributeDescription2) ? attributeDescription : null)).EditorVisibilityHint))
			{
				InsertCategoryNodes(impl, classNode, lDictionary, attributeDescription);
				AbstractShowPropertyNode abstractShowPropertyNode = classNode;
				if (attributeDescription.ParentCategory != Guid.Empty && lDictionary.TryGetValue(attributeDescription.ParentCategory, out var value))
				{
					abstractShowPropertyNode = value;
				}
				AttributeNode childNode = new AttributeNode(this, abstractShowPropertyNode, attributeDescription.Title, val.AttributeId);
				abstractShowPropertyNode.AddChild(childNode);
			}
		}
		base.UnderlyingModel.AddRootNode(classNode);
	}

	private void InsertCategoryNodes(ISFCImplementationObject impl, AbstractShowPropertyNode parent, LDictionary<Guid, AbstractShowPropertyNode> dictCategories, ISFCAttributeDescription desc)
	{
		ISFCAttributeCategory category = impl.GetCategory(desc.ParentCategory);
		InsertCategoryNodes(impl, parent, dictCategories, category);
	}

	private AbstractShowPropertyNode InsertCategoryNodes(ISFCImplementationObject impl, AbstractShowPropertyNode parent, LDictionary<Guid, AbstractShowPropertyNode> dictCategories, ISFCAttributeCategory category)
	{
		if (!dictCategories.TryGetValue(category.Id, out var value))
		{
			value = new CategoryNode(this, parent, category.Title);
			dictCategories[category.Id] = value;
			if (category.ParentCategory != Guid.Empty)
			{
				ISFCAttributeCategory category2 = impl.GetCategory(category.ParentCategory);
				parent = InsertCategoryNodes(impl, parent, dictCategories, category2);
			}
			parent.AddChild(value);
		}
		return value;
	}
}

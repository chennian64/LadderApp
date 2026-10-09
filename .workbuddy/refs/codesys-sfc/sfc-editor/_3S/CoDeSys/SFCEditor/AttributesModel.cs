#define DEBUG
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class AttributesModel : AbstractTreeTableModel
{
	public AttributesModel(IDiffItem[] diffAttributes, ISFCImplementationObject sfcImplObjLeft, ISFCImplementationObject sfcImplObjRight, string stLeftColumnTitle, string stRightColumnTitle)
	{
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		base.UnderlyingModel.AddColumn(Strings.GetString("SFCCompare_Name"), HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(stLeftColumnTitle, HorizontalAlignment.Left, PropertiesComparerRenderer.Singleton, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(stRightColumnTitle, HorizontalAlignment.Left, PropertiesComparerRenderer.Singleton, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		foreach (IDiffItem val in diffAttributes)
		{
			if ((int)val.DiffState != 0)
			{
				Debug.Assert(val.LeftItem is ISFCAttribute);
				Debug.Assert(val.RightItem is ISFCAttribute);
				string title = sfcImplObjLeft.GetAttributeDescription(((ISFCAttribute)/*isinst with value type is only supported in some contexts*/).AttributeId).Title;
				string value = ((ISFCAttribute)/*isinst with value type is only supported in some contexts*/).Value.Value;
				object rightItem = val.RightItem;
				AttributeDiffNode node = new AttributeDiffNode(val, title, value, ((ISFCAttribute)((rightItem is ISFCAttribute) ? rightItem : null)).Value.Value);
				base.UnderlyingModel.AddRootNode(node);
			}
		}
	}
}

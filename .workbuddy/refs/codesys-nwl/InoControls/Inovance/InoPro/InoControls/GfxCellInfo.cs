using System.Collections.Generic;
using System.Runtime.Serialization;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class GfxCellInfo
{
	[DataMember(Name = "Focused", Order = 1)]
	internal bool Focused { get; set; }

	[DataMember(Name = "Properties", Order = 4)]
	internal Dictionary<string, string> Properties { get; set; }

	[DataMember(Name = "Attributes", Order = 3)]
	internal LDictionary<string, string> StandardAttributes { get; set; }

	[DataMember(Name = "Text", Order = 0)]
	internal string Text { get; set; }

	[DataMember(Name = "Visible", Order = 2)]
	internal bool Visible { get; set; }

	public GfxCellInfo(GfxCell gfxCell)
	{
		Focused = gfxCell.Focused;
		Text = gfxCell.Text;
		Visible = gfxCell.Visible;
		StandardAttributes = new LDictionary<string, string>();
		GfxCellAttributes attributes = gfxCell.Attributes;
		object obj = attributes[StandardCellAttributes.FORE_COLOR];
		object obj2 = attributes[StandardCellAttributes.BACK_COLOR];
		object obj3 = attributes[StandardCellAttributes.FONT];
		object obj4 = attributes[StandardCellAttributes.CURSOR];
		if (obj != null)
		{
			StandardAttributes["Forecolor"] = obj.ToString();
		}
		if (obj2 != null)
		{
			StandardAttributes["Backcolor"] = obj2.ToString();
		}
		if (obj3 != null)
		{
			StandardAttributes["Font"] = obj3.ToString();
		}
		if (obj4 != null)
		{
			StandardAttributes["Cursor"] = obj4.ToString();
		}
		if (gfxCell is IUiaVisibleContentProvider)
		{
			Properties = (gfxCell as IUiaVisibleContentProvider).GetSerializedRepresentation();
		}
	}

	public bool ShouldSerializeProperties()
	{
		return Properties != null;
	}
}

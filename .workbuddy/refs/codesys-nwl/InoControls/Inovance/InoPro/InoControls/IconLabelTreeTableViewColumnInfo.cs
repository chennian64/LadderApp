using System.Runtime.Serialization;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class IconLabelTreeTableViewColumnInfo : GeneralTreeTableViewColumnInfo
{
	[DataMember(Name = "Image", Order = 3)]
	public string Image { get; set; }

	public IconLabelTreeTableViewColumnInfo(IconLabelTreeTableViewCellData data)
		: base("")
	{
		base.Type = "IconLabel";
		if (data != null)
		{
			if (data.Label is string)
			{
				base.Label = data.Label.ToString();
			}
			if (data.Image != null)
			{
				Image = ImageConverterHelper.ImageToBase64Sting(data.Image);
			}
		}
	}

	public bool ShouldSerializeImage()
	{
		return !string.IsNullOrEmpty(Image);
	}
}

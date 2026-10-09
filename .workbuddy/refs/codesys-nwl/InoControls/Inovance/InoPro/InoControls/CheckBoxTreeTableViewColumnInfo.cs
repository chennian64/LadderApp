using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class CheckBoxTreeTableViewColumnInfo : GeneralTreeTableViewColumnInfo
{
	[DataMember(Name = "Checked", Order = 3)]
	public bool Checked { get; set; }

	public CheckBoxTreeTableViewColumnInfo(bool bChecked)
		: base("")
	{
		base.Type = "CheckBox";
		Checked = bChecked;
	}
}

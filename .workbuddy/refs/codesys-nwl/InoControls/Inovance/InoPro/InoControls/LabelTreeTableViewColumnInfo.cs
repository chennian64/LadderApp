using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class LabelTreeTableViewColumnInfo : GeneralTreeTableViewColumnInfo
{
	public LabelTreeTableViewColumnInfo(string stLabel)
		: base(stLabel)
	{
		base.Type = "Label";
	}
}

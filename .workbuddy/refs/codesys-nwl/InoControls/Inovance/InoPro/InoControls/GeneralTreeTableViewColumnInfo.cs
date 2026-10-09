using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class GeneralTreeTableViewColumnInfo : AbstractTreeTableViewColumnInfo
{
	[DataMember(Name = "Label", Order = 2)]
	public string Label { get; set; }

	public GeneralTreeTableViewColumnInfo(string stLabel)
	{
		Label = stLabel;
	}

	public bool ShouldSerializeLabel()
	{
		return Label != null;
	}
}

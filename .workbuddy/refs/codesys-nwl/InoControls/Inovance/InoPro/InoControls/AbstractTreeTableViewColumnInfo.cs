using System.Collections.Generic;
using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal abstract class AbstractTreeTableViewColumnInfo
{
	[DataMember(Name = "Content", Order = 1)]
	public Dictionary<string, string> Content { get; set; }

	[DataMember(Name = "Type", Order = 0)]
	public string Type { get; set; }

	public bool ShouldSerializeContent()
	{
		return Content != null;
	}

	public bool ShouldSerializeType()
	{
		return Type != null;
	}
}

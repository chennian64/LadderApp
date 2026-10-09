using System.Runtime.Serialization;

namespace Inovance.InoPro.InoControls;

[DataContract]
internal class SpecificTreeTableViewColumnInfo : AbstractTreeTableViewColumnInfo
{
	public SpecificTreeTableViewColumnInfo(ITreeTableViewRenderer3 specificRenderer, TreeTableViewNode node, int nColumnIndex)
	{
		base.Type = specificRenderer.RendererType;
		base.Content = specificRenderer.GetSerializedRepresentation(node, nColumnIndex);
	}
}

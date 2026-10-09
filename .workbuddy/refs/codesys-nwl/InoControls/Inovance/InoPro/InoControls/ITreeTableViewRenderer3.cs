using System.Collections.Generic;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewRenderer3 : ITreeTableViewRenderer2, ITreeTableViewRenderer
{
	string RendererType { get; }

	Dictionary<string, string> GetSerializedRepresentation(TreeTableViewNode node, int nColumnIndex);
}

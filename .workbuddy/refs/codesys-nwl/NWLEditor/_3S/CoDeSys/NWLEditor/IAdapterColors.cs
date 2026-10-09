using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterColors
{
	Color ColorAdded { get; }

	Color ColorChanged { get; }

	Color ColorDeleted { get; }

	Color ColorInserted { get; }
}

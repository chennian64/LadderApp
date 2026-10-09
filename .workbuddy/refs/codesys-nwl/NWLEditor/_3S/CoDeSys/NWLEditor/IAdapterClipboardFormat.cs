namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterClipboardFormat
{
	string ClipboardNetworkList { get; }

	string ClipboardNetwork { get; }

	string ClipboardTree { get; }

	string ClipboardTreeInLine { get; }

	string ClipboardOperand { get; }
}

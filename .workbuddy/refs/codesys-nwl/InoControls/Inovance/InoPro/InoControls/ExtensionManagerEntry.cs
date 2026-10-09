namespace Inovance.InoPro.InoControls;

internal class ExtensionManagerEntry
{
	private TextAreaExtension _extension;

	private int _nLayer;

	public TextAreaExtension Extension => _extension;

	public int Layer => _nLayer;

	public ExtensionManagerEntry(int nLayer, TextAreaExtension extension)
	{
		_nLayer = nLayer;
		_extension = extension;
	}
}

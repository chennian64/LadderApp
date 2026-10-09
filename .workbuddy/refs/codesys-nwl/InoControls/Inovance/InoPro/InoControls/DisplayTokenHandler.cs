using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class DisplayTokenHandler : DefaultTokenHandler
{
	protected ITabExpander _expander;

	protected string _stText;

	protected SyntaxStyle[] _styles;

	protected int _x;

	public Chunk Chunks => _firstToken;

	protected override Chunk CreateToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox)
	{
		if (nId == Token.END)
		{
			return null;
		}
		Chunk chunk = new Chunk(nId, nOffset, nLength);
		chunk.Init(_stText, _expander, _x, _styles, g, inlineTextBox);
		_x += chunk.Width;
		return chunk;
	}

	public void Init(string stText, SyntaxStyle[] styles, ITabExpander expander)
	{
		Init();
		_x = 0;
		_styles = styles;
		_stText = stText;
		_expander = expander;
	}
}

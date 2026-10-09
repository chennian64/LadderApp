using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class DefaultTokenHandler : ITokenHandler
{
	protected Chunk _firstToken;

	protected Token _lastToken;

	public Token Tokens => _firstToken;

	protected void AddToken(Chunk token)
	{
		if (_firstToken == null)
		{
			_firstToken = token;
			_lastToken = token;
			return;
		}
		_lastToken.Next = token;
		if (token != null)
		{
			token.Prev = _lastToken;
		}
		_lastToken = _lastToken.Next;
	}

	protected virtual Chunk CreateToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox)
	{
		return new Chunk(nId, nOffset, nLength);
	}

	public virtual void HandleToken(byte nId, int nOffset, int nLength, Graphics g, IInlineTextBox inlineTextBox)
	{
		Chunk chunk = CreateToken(nId, nOffset, nLength, g, inlineTextBox);
		if (chunk != null)
		{
			AddToken(chunk);
		}
	}

	public void Init()
	{
		_firstToken = null;
		_lastToken = null;
	}
}

#include "stdafx.h"
#include "UIImageLoader.h"

typedef std::shared_ptr<stImageStructure> pImageSt_ptr;

std::vector<UI::Image*> vImageResource;

namespace UI
{
ImageLoader::ImageLoader()
{
}

ImageLoader::~ImageLoader()
{
}

bool __declspec(naked) DecryptBMP( char * pBuffer, UINT uSize )
{
	__asm
	{
		MOV EAX, 0x0063C190;
		JMP EAX;
	}
}

__declspec(naked) bool DecryptTGA( char * pBuffer, UINT uSize )
{
	__asm
	{
		MOV EAX, 0x0063C1E0;
		JMP EAX;
	}
}


void ImageLoader::SetScale( UI::Image * pImage, int iW, int iH, D3DXVECTOR2 * pVector )
{
	if ( pImage->GetWidth() > iW )
		pVector->x = (float)pImage->GetWidth() / (float)iW;
	else
		pVector->x = (float)iW / (float)pImage->GetWidth();

	if ( pImage->GetHeight() > iH )
		pVector->y = (float)pImage->GetHeight() / (float)iH;
	else
		pVector->y = (float)iH / (float)pImage->GetHeight();
}

class Image * ImageLoader::Swap(Image * ptr)
{
	for ( UINT u = 0; u < vImageResource.size(); u++ )
	{
		if ( vImageResource[u]->GetPointer() == ptr )
		{
			char szFileName[256];
			STRINGCOPY( szFileName, vImageResource[u]->GetFileName() );
			vImageResource[u]->SetFile( "t" );
			delete vImageResource[u];
			vImageResource[u] = LoadImage( szFileName );
			return vImageResource[u];
			break;
		}
	}
	return NULL;
}

UI::Image * ImageLoader::LoadImage( const char * pszFile, ... )
{
	char szBuf[ 1024 ];
	ZeroMemory( szBuf, 1024 );
	va_list ap;
	va_start( ap, pszFile );
	_vsnprintf_s( szBuf, 1024, 1023, pszFile, ap );
	va_end( ap );

	// Get the size of string
	int iStrNameSize = lstrlenA( szBuf );
	if ( iStrNameSize <= 4 )
	{
		return NULL;
	}

	for ( UINT u = 0; u < vImageResource.size(); u++ )
	{
		if ( STRINGCOMPARE( vImageResource[u]->GetFileName(), szBuf ) )
		{
			vImageResource[u]->AddRef();
			return vImageResource[u];
		}
	}

	D3DXIMAGE_INFO SrcInfo = {};

	// Open File Memory
	FILE * fp;
	fopen_s( &fp, szBuf, "rb" );
	if ( fp )
	{
		// Get File Size
		fseek( fp, 0, SEEK_END );
		const long size = ftell( fp );
		if ( size <= 0 ) { fclose( fp ); return NULL; }
		const UINT uFileSize = static_cast<UINT>( size );
		fseek( fp, 0, SEEK_SET );

		// Buffer Read
		std::vector<char> buffer( uFileSize );
		char * pBuffer = buffer.data();

		// Read Buffer
		const size_t bytesRead = fread( pBuffer, 1, uFileSize, fp );
		fclose( fp );
		if ( bytesRead != uFileSize ) return NULL;

		// Check Decrypt
		std::string strFileExtension = GetFileExtension( szBuf );
		if ( strFileExtension.compare( "bmp" ) == 0 )
		{
			if ( !DecryptBMP( pBuffer, uFileSize ) )
			{
				return NULL;
			}			
		}
		if ( strFileExtension.compare( "tga" ) == 0 )
		{
			if ( !DecryptTGA( pBuffer, uFileSize ) )
			{
				return NULL;
			}			
		}


		// Get Image Info
		if ( FAILED( D3DXGetImageInfoFromFileInMemory( pBuffer, uFileSize, &SrcInfo ) ) )
			return NULL;

		// Indexed PNGs need expansion on devices without palette texture support.
		const D3DFORMAT format = SrcInfo.Format == D3DFMT_P8 || SrcInfo.Format == D3DFMT_A8P8
			? D3DFMT_A8R8G8B8 : (D3DFORMAT)D3DX_FROM_FILE;
		IDirect3DTexture9 * hTexture = nullptr;
		const HRESULT result = D3DXCreateTextureFromFileInMemoryEx( DX::Graphic::GetDevice(),
			pBuffer, uFileSize, SrcInfo.Width, SrcInfo.Height, 1, 0, format, D3DPOOL_MANAGED,
			D3DX_DEFAULT, D3DX_DEFAULT, SrcInfo.ImageFileFormat == D3DXIFF_BMP ? D3DCOLOR_ARGB( 255, 0, 0, 0 ) : 0,
			&SrcInfo, NULL, &hTexture );
		if ( FAILED( result ) || !hTexture )
			return NULL;

		UI::Image * pImage = new UI::Image();
		pImage->SetWidth( SrcInfo.Width );
		pImage->SetHeight( SrcInfo.Height );
		pImage->SetFormat( SrcInfo.ImageFileFormat );
		pImage->SetFile( szBuf );
		pImage->SetID( vImageResource.size(), hTexture );

		vImageResource.push_back( pImage );

		pImage->AddRef();

		return pImage;
	}

	return NULL;
}

std::pair<UI::Image *, UI::Image *> ImageLoader::LoadActiveImage( char * pszFile1, char * pszFile2 )
{
	UI::Image * f = ImageLoader::LoadImage( pszFile1 );
	UI::Image * s = ImageLoader::LoadImage( pszFile2 );
	return std::pair<UI::Image *, UI::Image *>( f, s );
}

void ImageLoader::DeleteImage( Image * ptr )
{
	if ( ptr )
	{
		ptr->DecRef();

		if ( ptr->GetRef() == 0 )
		{
			for ( std::vector<UI::Image*>::iterator it = vImageResource.begin(); it != vImageResource.end(); it++ )
			{
				UI::Image * pc = (*it);

				if ( pc == ptr )
				{
					LPDIRECT3DTEXTURE9 lp = pc->GetTexture();
					RELEASE( lp );
					SAFE_DELETE( pc );

					it = vImageResource.erase( it );
					break;
				}
			}
		}
	}
}


}
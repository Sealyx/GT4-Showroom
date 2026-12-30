        void setLogoRoot(const std::filesystem::path& path)
        {
            logos.setRoot(path);
            collectionPath = assetPath(path.parent_path() / L"showroom/collection.png");
            if (!std::filesystem::exists(collectionPath))
            {
                collectionPath = assetPath(path.parent_path() / L"collection.png");
            }
            if (collectionLogo.texture)
            {
                collectionLogo.texture->Release();
                collectionLogo = {};
            }
            collectionTried = false;
            for (auto** atlas : {&scriptTitleFont, &bikeTitleFont})
            {
                if (*atlas)
                {
                    (*atlas)->Release();
                    *atlas = nullptr;
                }
            }
            customStudioPath = assetPath(path.parent_path() / L"studios.txd");
            releaseCustomStudio();
        }

        void ensureUiAssets(IDirect3DDevice9* d)
        {
            if (d)
            {
                fontCreate(d);
            }
        }
